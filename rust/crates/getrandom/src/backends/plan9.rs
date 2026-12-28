//! Implementation for Plan 9 (cc9 C runtime).
//!
//! Uses cc9's `arc4random_buf`, which reads from `/dev/random` under a lock
//! and exits on entropy failure rather than falling back to a weak generator.
use crate::Error;
use core::{ffi::c_void, mem::MaybeUninit};

pub use crate::util::{inner_u32, inner_u64};

#[inline]
pub fn fill_inner(dest: &mut [MaybeUninit<u8>]) -> Result<(), Error> {
    let len = libc::c_ulong::try_from(dest.len()).map_err(|_| Error::UNEXPECTED)?;
    // SAFETY: `dest` is a valid writable buffer of `len` bytes, and
    // `arc4random_buf` fully initializes it.
    unsafe {
        libc::arc4random_buf(dest.as_mut_ptr().cast::<c_void>(), len);
    }
    Ok(())
}
