use strial_core::{Document, Error, ShapeKind, Transform};

fn add(document: &mut Document, id: u128, x: f64) {
    document.begin_with_id(2.0, 0x112233ff, id).unwrap();
    document
        .append(&[strial_core::Sample {
            x,
            y: 0.0,
            time_us: 17,
            pressure: 0.0,
            flags: 0,
        }])
        .unwrap();
    document.finish().unwrap();
}

#[test]
fn id_survives_erase_undo_redo_transform_and_snapshot() {
    let mut d = Document::default();
    add(&mut d, 0x0123456789abcdef0123456789abcdef, 1.0);
    let revision = d.state().revision;
    let id = d.read_stroke_id(revision, 0).unwrap();
    assert_eq!(id, 0x0123456789abcdef0123456789abcdef);
    d.transform_strokes(revision, &[0], &Transform::translate(4.0, 8.0))
        .unwrap();
    d.erase_stroke(d.state().revision, 0).unwrap();
    assert_eq!(d.state().stroke_count, 0);
    d.undo().unwrap();
    assert_eq!(d.read_stroke_id(d.state().revision, 0).unwrap(), id);
    d.redo().unwrap();
    d.undo().unwrap();
    assert_eq!(d.read_stroke_id(d.state().revision, 0).unwrap(), id);

    let bytes = d.save().unwrap();
    assert_eq!(&bytes[..8], b"STRIAL04");
    let mut reopened = Document::default();
    reopened.load(&bytes).unwrap();
    assert_eq!(
        reopened
            .read_stroke_id(reopened.state().revision, 0)
            .unwrap(),
        id
    );
    assert_eq!(reopened.state().can_undo, 0);
    assert_eq!(reopened.state().can_redo, 0);
    assert_eq!(reopened.undo(), Err(Error::InvalidState));
    assert_eq!(
        reopened
            .read_stroke_id(reopened.state().revision, 0)
            .unwrap(),
        id
    );
    add(&mut reopened, 27, 2.0);
    reopened.undo().unwrap();
    assert_eq!(reopened.state().stroke_count, 1);
    reopened.redo().unwrap();
    assert_eq!(
        reopened
            .read_stroke_id(reopened.state().revision, 1)
            .unwrap(),
        27
    );
}

#[test]
fn begin_is_atomic_and_identity_cannot_be_rebound_or_duplicated() {
    let mut d = Document::default();
    add(&mut d, 26, 1.0);
    assert_eq!(d.begin_with_id(2.0, 0, 26), Err(Error::InvalidArgument));
    assert_eq!(d.state().has_active, 0);
    let revision = d.state().revision;
    assert_eq!(d.set_stroke_id(revision, 0, 99), Err(Error::InvalidState));
    assert_eq!(d.set_stroke_id(revision, 0, 26), Ok(()));
    assert_eq!(d.state().revision, revision);

    d.begin(2.0, 0).unwrap();
    d.append(&[strial_core::Sample {
        x: 4.0,
        y: 0.0,
        time_us: 20,
        pressure: 0.0,
        flags: 0,
    }])
    .unwrap();
    d.finish().unwrap();
    assert_eq!(d.read_stroke_id(d.state().revision, 1).unwrap(), 0);
    assert_eq!(
        d.set_stroke_id(d.state().revision, 1, 26),
        Err(Error::InvalidArgument)
    );
    d.set_stroke_id(d.state().revision, 1, 27).unwrap();
    assert_eq!(d.read_stroke_id(d.state().revision, 1).unwrap(), 27);
    d.undo().unwrap();
    d.redo().unwrap();
    assert_eq!(d.read_stroke_id(d.state().revision, 1).unwrap(), 27);
    assert_eq!(
        &d.copy_strokes(d.state().revision, &[0]).unwrap()[..8],
        b"STRIAL01"
    );
}

#[test]
fn split_and_regularize_clear_ids_and_duplicate_snapshot_is_rejected_atomically() {
    let mut d = Document::default();
    add(&mut d, 42, 1.0);
    let bytes = d.save().unwrap();
    let mut duplicate = bytes.clone();
    // 第二笔与第一笔共享身份，必须整份拒绝而不是根据下标猜一个身份。
    duplicate.splice(24..28, 42u128.to_le_bytes());
    duplicate.extend_from_slice(&bytes[32..]);
    let mut target = Document::default();
    assert_eq!(target.load(&duplicate), Err(Error::InvalidData));
    assert_eq!(target.state().stroke_count, 0);

    let mut source = Document::default();
    source.begin_with_id(2.0, 0, 42).unwrap();
    source
        .append(
            &(0..3)
                .map(|x| strial_core::Sample {
                    x: x as f64,
                    y: 0.0,
                    time_us: 0,
                    pressure: 0.0,
                    flags: 0,
                })
                .collect::<Vec<_>>(),
        )
        .unwrap();
    source.finish().unwrap();
    source
        .erase_path(
            source.state().revision,
            &[strial_core::Point { x: 1.0, y: 0.0 }],
            0.1,
        )
        .unwrap();
    assert_eq!(source.state().stroke_count, 2);
    for index in 0..2 {
        assert_eq!(
            source
                .read_stroke_id(source.state().revision, index)
                .unwrap(),
            0
        );
    }

    let mut other = Document::default();
    other.begin_with_id(2.0, 0, 105).unwrap();
    other
        .append(&[
            strial_core::Sample {
                x: 0.0,
                y: 0.0,
                time_us: 0,
                pressure: 0.0,
                flags: 0,
            },
            strial_core::Sample {
                x: 4.0,
                y: 0.0,
                time_us: 1,
                pressure: 0.0,
                flags: 0,
            },
        ])
        .unwrap();
    other.finish().unwrap();
    other
        .regularize_stroke(other.state().revision, 0, ShapeKind::Line, false)
        .unwrap();
    assert_eq!(other.read_stroke_id(other.state().revision, 0).unwrap(), 0);
}
