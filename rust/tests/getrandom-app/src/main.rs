use std::fmt::Write as _;
use std::mem::MaybeUninit;

fn hex(bytes: &[u8]) -> String {
    let mut out = String::with_capacity(bytes.len() * 2);
    for byte in bytes {
        let _ = write!(&mut out, "{byte:02x}");
    }
    out
}

fn main() {
    let mut empty = [];
    getrandom::fill(&mut empty).expect("empty fill");
    println!("empty_fill_ok");

    let mut first = [0u8; 32];
    getrandom::fill(&mut first).expect("fill first");
    let mut second = [0u8; 32];
    getrandom::fill(&mut second).expect("fill second");
    assert!(first.iter().any(|&b| b != 0), "first fill all zero");
    assert!(second.iter().any(|&b| b != 0), "second fill all zero");
    assert_ne!(first, second, "two fills identical");

    let mut uninit = [MaybeUninit::<u8>::uninit(); 16];
    let filled = getrandom::fill_uninit(&mut uninit).expect("fill_uninit");
    assert_eq!(filled.len(), 16);
    assert!(filled.iter().any(|&b| b != 0), "uninit fill all zero");

    let word32 = getrandom::u32().expect("u32");
    let word64 = getrandom::u64().expect("u64");
    let _: std::io::Error = getrandom::Error::UNEXPECTED.into();

    println!("fill_first={}", hex(&first));
    println!("fill_second={}", hex(&second));
    println!("fill_uninit={}", hex(filled));
    println!("u32={word32:08x}");
    println!("u64={word64:016x}");
    println!("GETRANDOM_TEST_PASS");
}
