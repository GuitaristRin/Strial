//! 实验性 C ABI；调用方内存义务参 include/strial.h 与 spec/M0.md。
mod buffers;
mod exports;
use std::{
    collections::BTreeMap,
    panic::catch_unwind,
    sync::{Arc, Mutex, OnceLock},
};
use strial_core::{Document, Error, Result};

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct StrokeId {
    pub high: u64,
    pub low: u64,
}
impl StrokeId {
    pub fn value(self) -> u128 {
        ((self.high as u128) << 64) | self.low as u128
    }
}
fn stroke_id(value: u128) -> StrokeId {
    StrokeId {
        high: (value >> 64) as u64,
        low: value as u64,
    }
}

type Engine = Arc<Mutex<Document>>;
struct Registry {
    next: u64,
    engines: BTreeMap<u64, Engine>,
}
static ENGINES: OnceLock<Mutex<Registry>> = OnceLock::new();

fn registry() -> &'static Mutex<Registry> {
    ENGINES.get_or_init(|| {
        Mutex::new(Registry {
            next: 1,
            engines: BTreeMap::new(),
        })
    })
}

fn create() -> Result<u64> {
    let mut r = registry().lock().map_err(|_| Error::Internal)?;
    let id = r.next;
    let next = id.checked_add(1).ok_or(Error::LimitExceeded)?;
    r.engines
        .insert(id, Arc::new(Mutex::new(Document::default())));
    r.next = next;
    Ok(id)
}

fn destroy(handle: u64) -> Result<()> {
    registry()
        .lock()
        .map_err(|_| Error::Internal)?
        .engines
        .remove(&handle)
        .ok_or(Error::InvalidHandle)?;
    Ok(())
}

fn with_doc<T>(handle: u64, operation: impl FnOnce(&mut Document) -> Result<T>) -> Result<T> {
    // 注册表只保护查找，不把不同文档的计算串行化。
    let engine = registry()
        .lock()
        .map_err(|_| Error::Internal)?
        .engines
        .get(&handle)
        .cloned()
        .ok_or(Error::InvalidHandle)?;
    let mut document = engine.lock().map_err(|_| Error::Internal)?;
    operation(&mut document)
}

fn guard(operation: impl FnOnce() -> Result<()> + std::panic::UnwindSafe) -> u32 {
    match catch_unwind(operation) {
        Ok(Ok(())) => 0,
        Ok(Err(e)) => e as u32,
        Err(payload) => {
            // 自定义 panic payload 的析构也可能再次 panic，ABI 边界不能执行它。
            std::mem::forget(payload);
            Error::Internal as u32
        }
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn st_abi_version() -> u32 {
    1
}

#[unsafe(no_mangle)]
pub extern "C" fn st_features() -> u64 {
    // 各能力位的规格见 spec/M0.md 至 spec/M20.md；bit 17 为宿主笔画身份。
    0b111111111111111111
}

#[unsafe(no_mangle)]
pub extern "C" fn st_destroy(handle: u64) -> u32 {
    guard(|| destroy(handle))
}

#[unsafe(no_mangle)]
pub extern "C" fn st_begin(handle: u64, width: f64, color: u32) -> u32 {
    guard(|| with_doc(handle, |d| d.begin(width, color)))
}

/// # Safety
/// 身份指针有效、对齐，整个调用期间可读且不与其他输出重叠。
#[unsafe(no_mangle)]
pub unsafe extern "C" fn st_begin_with_id(
    handle: u64,
    width: f64,
    color: u32,
    id: *const StrokeId,
) -> u32 {
    guard(|| {
        buffers::required(id)?;
        let id = unsafe { id.read() };
        with_doc(handle, |d| d.begin_with_id(width, color, id.value()))
    })
}

macro_rules! operation {
    ($symbol:ident, $method:ident) => {
        #[unsafe(no_mangle)]
        pub extern "C" fn $symbol(handle: u64) -> u32 {
            guard(|| with_doc(handle, |d| d.$method()))
        }
    };
}
operation!(st_finish, finish);
operation!(st_cancel, cancel);
operation!(st_undo, undo);
operation!(st_redo, redo);
