fn main() {
    slint_build::compile_with_config("ui/main.slint", slint_build::CompilerConfiguration::new().with_style("fluent-dark".into())).unwrap();
    // the program icon on Windows
    if std::env::var("CARGO_CFG_TARGET_OS").as_deref() == Ok("windows") {
        let mut res = winresource::WindowsResource::new();
        res.set_icon("../../windows/WolfCore-Engine.ico");
        if let Err(e) = res.compile() { println!("cargo:warning=no program icon: {e}"); }
    }
}
