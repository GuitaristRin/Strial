use super::*;
use crate::{
    StrokeId, st_begin, st_begin_with_id, st_cancel, st_destroy, st_features, st_finish, st_undo,
};

struct Handle(u64);
impl Handle {
    fn new() -> Self {
        let mut handle = 0;
        assert_eq!(unsafe { st_create(&mut handle) }, 0);
        Self(handle)
    }
}
impl Drop for Handle {
    fn drop(&mut self) {
        st_destroy(self.0);
    }
}

#[test]
fn opaque_ids_round_trip_through_c_abi_and_native_snapshot() {
    assert_eq!(std::mem::size_of::<State>(), 32);
    assert_eq!(std::mem::size_of::<StrokeInfo>(), 56);
    assert_eq!(std::mem::size_of::<ResampleOptions>(), 40);
    assert_eq!(std::mem::offset_of!(ResampleOptions, reserved), 32);
    assert_eq!(st_features() & 131072, 131072);
    let document = Handle::new();
    let id = StrokeId {
        high: 0x0123456789abcdef,
        low: 0xfedcba9876543210,
    };
    assert_eq!(
        unsafe { st_begin_with_id(document.0, 2.0, 0xff00ffff, &id) },
        0
    );
    let input = Sample {
        x: 1.0,
        y: 2.0,
        time_us: 123,
        pressure: 0.0,
        flags: 0,
    };
    assert_eq!(unsafe { st_append(document.0, &input, 1) }, 0);
    let mut live = StrokeId::default();
    let mut state = State::default();
    assert_eq!(unsafe { st_get_state(document.0, &mut state) }, 0);
    assert_eq!(
        unsafe { st_read_stroke_id(document.0, state.revision, 0, &mut live) },
        0
    );
    assert_eq!(live, id);
    assert_eq!(st_finish(document.0), 0);
    assert_eq!(unsafe { st_get_state(document.0, &mut state) }, 0);
    assert_eq!(
        unsafe { st_set_stroke_id(document.0, state.revision, 0, &id) },
        0
    );
    let before = state.revision;
    assert_eq!(unsafe { st_get_state(document.0, &mut state) }, 0);
    assert_eq!(state.revision, before);

    let mut size = 0;
    assert_eq!(
        unsafe { st_save(document.0, std::ptr::null_mut(), 0, &mut size) },
        4
    );
    let bytes = st_alloc(size);
    assert_ne!(bytes, std::ptr::null_mut());
    assert_eq!(unsafe { st_save(document.0, bytes, size, &mut size) }, 0);
    let data = unsafe { std::slice::from_raw_parts(bytes, size as usize) };
    assert_eq!(&data[..8], b"STRIAL04");

    let restored = Handle::new();
    assert_eq!(unsafe { st_load(restored.0, bytes, size) }, 0);
    assert_eq!(unsafe { st_get_state(restored.0, &mut state) }, 0);
    assert_eq!(state.can_undo, 0);
    assert_eq!(state.can_redo, 0);
    assert_eq!(
        unsafe { st_read_stroke_id(restored.0, state.revision, 0, &mut live) },
        0
    );
    assert_eq!(live, id);
    unsafe {
        st_erase_stroke(restored.0, state.revision, 0);
    }
    assert_eq!(st_undo(restored.0), 0);
    assert_eq!(unsafe { st_get_state(restored.0, &mut state) }, 0);
    assert_eq!(
        unsafe { st_read_stroke_id(restored.0, state.revision, 0, &mut live) },
        0
    );
    assert_eq!(live, id);
    unsafe {
        st_free(bytes, size);
    }

    // 原有调用方仍然可以使用零身份路径。
    let legacy = Handle::new();
    assert_eq!(st_begin(legacy.0, 2.0, 0), 0);
    assert_eq!(st_cancel(legacy.0), 0);
}
