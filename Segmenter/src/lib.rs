//! C interface to a single immutable, embedded predictor. Never retain caller buffers.
use std::{cell::RefCell, panic::catch_unwind, ptr, slice, str};
use vaporetto::{Model, Predictor, Sentence};

thread_local! {
    static SENTENCE: RefCell<Sentence> = RefCell::new(Sentence::default());
}

#[inline]
fn utf16_len(s: &str) -> u32 {
    let mut len = 0u32;
    for &b in s.as_bytes() {
        len += u32::from((b as i8) >= -64) + u32::from(b >= 0xF0);
    }
    len
}

#[no_mangle]
pub extern "C" fn saltor_create() -> *mut Predictor {
    catch_unwind(|| {
        let model = Model::read(&include_bytes!("../model.bin")[..]).ok()?;
        let predictor = Predictor::new(model, false).ok()?;
        Some(Box::into_raw(Box::new(predictor)))
    })
    .ok()
    .flatten()
    .unwrap_or(ptr::null_mut())
}

/// # Safety
/// Pass a live handle returned by saltor_create exactly once, after the last call.
#[no_mangle]
pub unsafe extern "C" fn saltor_destroy(handle: *mut Predictor) {
    if !handle.is_null() {
        drop(Box::from_raw(handle));
    }
}

/// # Safety
/// Handle and input must be readable, output writable for capacity u32s,
/// with no overlapping buffers. Discard any partial output on failure.
#[no_mangle]
pub unsafe extern "C" fn saltor_ends(
    handle: *const Predictor,
    input: *const u8,
    bytes: usize,
    output: *mut u32,
    capacity: usize,
) -> isize {
    if handle.is_null() || bytes > 65536 || capacity > 65536 {
        return -1;
    }
    if bytes == 0 {
        return 0;
    }
    if input.is_null() || output.is_null() {
        return -1;
    }
    catch_unwind(|| {
        let text = str::from_utf8(slice::from_raw_parts(input, bytes)).ok()?;
        let ends = slice::from_raw_parts_mut(output, capacity);
        SENTENCE.with(|cell| {
            let mut sentence = cell.borrow_mut();
            let result = (|| {
                sentence.update_raw(text).ok()?;
                (*handle).predict(&mut sentence);
                let mut offset = 0u32;
                let mut count = 0usize;
                for token in sentence.iter_tokens() {
                    offset += utf16_len(token.surface());
                    *ends.get_mut(count)? = offset;
                    count += 1;
                }
                Some(count as isize)
            })();
            // Clear user text from the reusable buffer while keeping heap capacities warm.
            let _ = sentence.update_raw(" ");
            result
        })
    })
    .ok()
    .flatten()
    .unwrap_or(-1)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn utf16_length_matches_std() {
        for s in ["", "abc", "café", "私は東京都に住んでいます。", "🐈猫", "👨‍👩‍👧‍👦", "𠀋"] {
            assert_eq!(utf16_len(s) as usize, s.encode_utf16().count(), "{s}");
        }
    }

    #[test]
    fn utf16_and_invalid_buffers() {
        let h = saltor_create();
        assert!(!h.is_null());
        let s = "私は東京都に住んでいます。";
        let mut out = [0; 32];
        unsafe {
            assert_eq!(saltor_ends(h, s.as_ptr(), s.len(), out.as_mut_ptr(), 1), -1);
            assert_eq!(saltor_ends(h, [255].as_ptr(), 1, out.as_mut_ptr(), 32), -1);
            assert_eq!(saltor_ends(h, ptr::null(), 0, ptr::null_mut(), 0), 0);
            let n = saltor_ends(h, s.as_ptr(), s.len(), out.as_mut_ptr(), 32);
            assert_eq!(&out[..n as usize], &[1, 2, 4, 5, 6, 8, 9, 10, 12, 13]);
            let s = "🐈猫";
            let n = saltor_ends(h, s.as_ptr(), s.len(), out.as_mut_ptr(), 32);
            assert_eq!(out[n as usize - 1], 3);
            saltor_destroy(h);
        }
    }
}
