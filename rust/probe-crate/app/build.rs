fn main() {
    let target_os = std::env::var("CARGO_CFG_TARGET_OS").unwrap_or_default();
    assert_eq!(target_os, "plan9", "expected a plan9 target, got {target_os:?}");
    println!("cargo:rustc-env=BUILD_RS_TARGET_OS={target_os}");
    println!("cargo:rerun-if-changed=build.rs");
}
