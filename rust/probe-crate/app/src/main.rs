probe_macro::plan9_message!();

fn main() {
    let msg = format!(
        "build.rs target={} | {} | libc::write on cc9\n",
        env!("BUILD_RS_TARGET_OS"),
        MACRO_MESSAGE
    );
    let n = unsafe {
        libc::write(
            libc::STDOUT_FILENO,
            msg.as_ptr() as *const libc::c_void,
            msg.len(),
        )
    };
    assert_eq!(n as usize, msg.len(), "short libc::write");
}
