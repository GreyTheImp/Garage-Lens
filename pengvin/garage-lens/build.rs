use std::path::PathBuf;

fn main() {
    let root = PathBuf::from(std::env::var_os("CARGO_MANIFEST_DIR").expect("CARGO_MANIFEST_DIR"));
    for dir in [
        "port",
        "../vise-bridge/sdk/include",
        "../sdk/pengvin-mod/include",
    ] {
        println!("cargo::rerun-if-changed={dir}");
    }
    for var in ["CXX", "CXXFLAGS"] {
        println!("cargo::rerun-if-env-changed={var}");
    }

    cc::Build::new()
        .cpp(true)
        .std("c++20")
        .opt_level(2)
        .debug(false)
        .cargo_metadata(false)
        .include("port")
        .include("../vise-bridge/sdk/include")
        .include("../sdk/pengvin-mod/include")
        .flag("-fPIC")
        .flag("-fvisibility=hidden")
        .flag("-fno-gnu-unique")
        .flag("-fno-omit-frame-pointer")
        .flag("-Wall")
        .flag("-Wextra")
        .flag("-Wno-unused-parameter")
        .flag("-Wno-missing-field-initializers")
        .flag(format!("-ffile-prefix-map={}=.", root.display()))
        .file("port/plugin.cpp")
        .file("port/snapshots/main.cpp")
        .file("port/snapshots/host.cpp")
        .compile("garage_lens_cpp");

    let out = PathBuf::from(std::env::var_os("OUT_DIR").expect("OUT_DIR"));
    println!("cargo::rustc-link-search=native={}", out.display());
    println!("cargo::rustc-link-lib=static=garage_lens_cpp");
    println!("cargo::rustc-link-lib=dylib=stdc++");
    println!("cargo::rustc-link-lib=dylib=pthread");
    println!("cargo::rustc-cdylib-link-arg=-Wl,-z,defs");
}
