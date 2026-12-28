use proc_macro::TokenStream;

#[proc_macro]
pub fn plan9_message(_input: TokenStream) -> TokenStream {
    let s = "proc-macro-expanded-on-host";
    format!("pub const MACRO_MESSAGE: &str = \"{s}\";").parse().unwrap()
}
