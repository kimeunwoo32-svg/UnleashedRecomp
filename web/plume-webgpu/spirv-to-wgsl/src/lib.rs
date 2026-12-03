use std::ffi::CString;
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::slice;

fn convert_spirv(bytes: &[u8]) -> Option<CString> {
    if bytes.is_empty() || (bytes.len() & 3) != 0 {
        return None;
    }

    let module = naga::front::spv::parse_u8_slice(
        bytes,
        &naga::front::spv::Options::default(),
    ).ok()?;

    let info = naga::valid::Validator::new(
        naga::valid::ValidationFlags::all(),
        naga::valid::Capabilities::all(),
    ).validate(&module).ok()?;

    let wgsl = naga::back::wgsl::write_string(
        &module,
        &info,
        naga::back::wgsl::WriterFlags::empty(),
    ).ok()?;

    CString::new(wgsl).ok()
}

/// Converts a SPIR-V module to WGSL.
/// Returns an owned NUL-terminated string and writes its byte length (excluding NUL).
/// The caller must release the returned pointer with unleashed_spv_free_wgsl().
#[no_mangle]
pub unsafe extern "C" fn unleashed_spv_to_wgsl(
    input: *const u8,
    input_len: usize,
    output_len: *mut usize,
) -> *mut std::ffi::c_char {
    if output_len.is_null() {
        return std::ptr::null_mut();
    }
    *output_len = 0;

    if input.is_null() || input_len == 0 {
        return std::ptr::null_mut();
    }

    let result = catch_unwind(AssertUnwindSafe(|| {
        let bytes = slice::from_raw_parts(input, input_len);
        convert_spirv(bytes)
    }));

    match result {
        Ok(Some(text)) => {
            *output_len = text.as_bytes().len();
            text.into_raw()
        }
        _ => std::ptr::null_mut(),
    }
}

/// Releases a string returned by unleashed_spv_to_wgsl().
#[no_mangle]
pub unsafe extern "C" fn unleashed_spv_free_wgsl(value: *mut std::ffi::c_char) {
    if !value.is_null() {
        drop(CString::from_raw(value));
    }
}
