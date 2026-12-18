use std::path::PathBuf;

fn main() {
    let dir = match std::env::var("JACCE_AUDIO_LIB_DIR") {
        Ok(d) => PathBuf::from(d),
        Err(_) => PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../work/audio-build"),
    };
    println!("cargo:rerun-if-env-changed=JACCE_AUDIO_LIB_DIR");
    for lib in ["jacce_codec2_plain", "jacce_speech_signal"] {
        let path = dir.join(format!("lib{lib}.a"));
        if !path.exists() {
            panic!("{} missing: build it with tools/interop/run.sh (cmake -S tests/audio)", path.display());
        }
        println!("cargo:rerun-if-changed={}", path.display());
        println!("cargo:rustc-link-lib=static={lib}");
    }
    println!("cargo:rustc-link-search=native={}", dir.display());

    println!("cargo:rustc-link-lib=dylib=stdc++");
    println!("cargo:rustc-link-lib=dylib=m");
}
