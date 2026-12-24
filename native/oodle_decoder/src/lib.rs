use oozextract::Extractor;
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::slice;

const MAX_INPUT: usize = 16 * 1024 * 1024;
const MAX_OUTPUT: usize = 256 * 1024 * 1024;

#[no_mangle]
pub unsafe extern "C" fn siwadroid_oodle_decode(
    input: *const u8,
    input_len: usize,
    output: *mut u8,
    output_capacity: usize,
) -> isize {
    if input.is_null() || output.is_null() || input_len < 2 ||
       input_len > MAX_INPUT || output_capacity == 0 || output_capacity > MAX_OUTPUT {
        return -1;
    }
    let input = slice::from_raw_parts(input, input_len);
    let output = slice::from_raw_parts_mut(output, output_capacity);
    match catch_unwind(AssertUnwindSafe(|| {
        let mut extractor = Extractor::new();
        extractor.read_from_slice(input, output)
    })) {
        Ok(Ok(written)) if written == output_capacity => written as isize,
        Ok(Ok(_)) => -2,
        Ok(Err(_)) => -3,
        Err(_) => -4,
    }
}

#[no_mangle]
pub extern "C" fn siwadroid_oodle_decoder_abi() -> u32 {
    1
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn abi_version_is_stable() {
        assert_eq!(siwadroid_oodle_decoder_abi(), 1);
    }

    #[test]
    fn rejects_null_and_out_of_bounds_buffers() {
        unsafe {
            assert_eq!(siwadroid_oodle_decode(std::ptr::null(), 2, std::ptr::null_mut(), 8), -1);
            let input = [0x8c_u8, 0x0a];
            let mut output = [0_u8; 8];
            assert_eq!(siwadroid_oodle_decode(input.as_ptr(), input.len(), output.as_mut_ptr(), 0), -1);
            assert_eq!(siwadroid_oodle_decode(input.as_ptr(), MAX_INPUT + 1, output.as_mut_ptr(), output.len()), -1);
            assert_eq!(siwadroid_oodle_decode(input.as_ptr(), input.len(), output.as_mut_ptr(), MAX_OUTPUT + 1), -1);
        }
    }
}
