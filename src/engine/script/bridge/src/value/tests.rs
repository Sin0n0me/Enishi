use super::{Kind, View};
use crate::{
    enishi_musubu_child, enishi_musubu_error, enishi_musubu_execute, enishi_musubu_free,
    enishi_musubu_value, enishi_musubu_view,
};
use std::mem::MaybeUninit;

#[test]
fn abi_exposes_named_children_until_execution_is_freed() {
    let source = b"struct Move { x: f32, y: f32 } fn main() -> Move { Move { x: 1.0, y: 2.0 } }";
    // The source spans the supplied length. All views are read while the execution owns them.
    unsafe {
        let execution = enishi_musubu_execute(source.as_ptr(), source.len());
        let mut length = 0;
        let error = enishi_musubu_error(execution, &mut length);
        assert_eq!(
            length,
            0,
            "{}",
            String::from_utf8_lossy(std::slice::from_raw_parts(error, length))
        );
        let root = enishi_musubu_value(execution);
        let mut view = MaybeUninit::<View>::uninit();
        enishi_musubu_view(root, view.as_mut_ptr());
        let root_view = view.assume_init();
        assert_eq!(root_view.kind, Kind::Struct as u32);
        assert_eq!(root_view.child_count, 2);
        for (index, (name, number)) in [("x", 1.0), ("y", 2.0)].into_iter().enumerate() {
            let child = enishi_musubu_child(root, index);
            assert!(!child.is_null());
            let mut view = MaybeUninit::<View>::uninit();
            enishi_musubu_view(child, view.as_mut_ptr());
            let child_view = view.assume_init();
            assert_eq!(
                std::slice::from_raw_parts(child_view.name, child_view.name_len),
                name.as_bytes()
            );
            assert_eq!(child_view.number, number);
        }
        assert!(enishi_musubu_child(root, root_view.child_count).is_null());
        enishi_musubu_free(execution);
    }
}
