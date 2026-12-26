mod execution;
mod value;

use execution::execute;
use std::panic::{AssertUnwindSafe, catch_unwind};
pub use value::{Node, View};

pub struct Execution {
    error: String,
    value: Node,
}

// All pointers returned below are borrowed from Execution until enishi_musubu_free.
/// # Safety
/// A non-null source must address length readable bytes in one allocation for the call.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn enishi_musubu_execute(source: *const u8, length: usize) -> *mut Execution {
    let outcome = catch_unwind(AssertUnwindSafe(|| {
        if source.is_null() {
            return Err("Source is null".into());
        }
        let bytes = unsafe { std::slice::from_raw_parts(source, length) };
        let source = std::str::from_utf8(bytes).map_err(|e| e.to_string())?;
        execute(source)
    }))
    .unwrap_or_else(|panic| {
        let message = panic
            .downcast_ref::<String>()
            .map(String::as_str)
            .or_else(|| panic.downcast_ref::<&str>().copied())
            .unwrap_or("unknown panic");
        Err(format!("Musubu execution failed: {message}"))
    });
    Box::into_raw(Box::new(match outcome {
        Ok(value) => Execution {
            error: String::new(),
            value,
        },
        Err(error) => Execution {
            error,
            value: Node::default(),
        },
    }))
}
/// # Safety
/// Pass null or a live handle returned by execute, exactly once. All borrowed nodes and views then expire.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn enishi_musubu_free(result: *mut Execution) {
    if !result.is_null() {
        drop(unsafe { Box::from_raw(result) });
    }
}
/// # Safety
/// The execution must be live and length must point to writable aligned storage. The bytes are borrowed from execution.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn enishi_musubu_error(
    result: *const Execution,
    length: *mut usize,
) -> *const u8 {
    let result = unsafe { &*result };
    unsafe {
        *length = result.error.len();
    }
    result.error.as_ptr()
}
/// # Safety
/// The execution must be live. The returned node is borrowed until the execution is freed.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn enishi_musubu_value(result: *const Execution) -> *const Node {
    &unsafe { &*result }.value
}
/// # Safety
/// The node must belong to a live execution. A non-null result borrows from the same execution.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn enishi_musubu_child(node: *const Node, index: usize) -> *const Node {
    unsafe { &*node }
        .child(index)
        .map_or(std::ptr::null(), |n| n)
}
/// # Safety
/// The node must belong to a live execution and view must point to writable aligned View storage. Its string spans borrow from the execution.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn enishi_musubu_view(node: *const Node, view: *mut View) {
    unsafe { *view = (&*node).view() };
}
