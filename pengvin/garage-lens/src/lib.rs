use std::ffi::{CStr, CString, c_char, c_int, c_void};
use std::fs::File;
use std::io::BufReader;
use std::os::unix::ffi::OsStrExt;
use std::panic::{AssertUnwindSafe, catch_unwind};
use std::path::Path;
use std::sync::Mutex;

use pengvin_mod::actions::{ActionId, KeyChord};
use pengvin_mod::config::ConfigId;
use pengvin_mod::input::{MOD_CTRL, MOD_SHIFT, VK_L};
use pengvin_mod::overlay::Overlay;
use pengvin_mod::{Host, NativeMod, declare_mod};
use vise_bridge::ViseBridgeMod;

type PngAllocFn = unsafe extern "C" fn(*mut c_void, u32, u32, *mut *mut u8) -> bool;
type PngDecodeFn = unsafe extern "C" fn(*const c_char, PngAllocFn, *mut c_void) -> bool;

unsafe extern "C" {
    fn garage_lens_set_host(host: *const pengvin_mod::HostApi);
    fn garage_lens_set_dirs(mod_dir: *const c_char, data_dir: *const c_char);
    fn garage_lens_set_png_decoder(decoder: PngDecodeFn);
    fn garage_lens_vise_plugin_init(host: *const c_void, info: *mut c_void) -> i32;
    fn garage_lens_vise_plugin_shutdown(host: *const c_void);
    fn garage_lens_draw_overlay(surface: *const Overlay);
    fn garage_lens_toggle_enabled();
    fn garage_lens_set_config(
        portraits: bool,
        standouts: bool,
        auto_venturas: bool,
        left_pct: c_int,
        top_pct: c_int,
        width_pct: c_int,
    );
}

#[derive(Clone, Copy)]
struct LensConfig {
    portraits: bool,
    standouts: bool,
    auto_venturas: bool,
    left_pct: i32,
    top_pct: i32,
    width_pct: i32,
}

impl Default for LensConfig {
    fn default() -> Self {
        Self {
            portraits: true,
            standouts: true,
            auto_venturas: true,
            left_pct: 15,
            top_pct: 34,
            width_pct: 21,
        }
    }
}

struct GarageLensMod {
    bridge: ViseBridgeMod,
    cfg: Mutex<LensConfig>,
}

impl GarageLensMod {
    fn push_config(&self, c: LensConfig) {
        unsafe {
            garage_lens_set_config(
                c.portraits,
                c.standouts,
                c.auto_venturas,
                c.left_pct,
                c.top_pct,
                c.width_pct,
            );
        }
    }
}

unsafe extern "C" fn on_toggle_enabled(_user: usize, _id: ActionId) {
    let _ = catch_unwind(AssertUnwindSafe(|| {
        unsafe { garage_lens_toggle_enabled() };
    }));
}

unsafe extern "C" fn on_portraits_change(user: usize, _id: ConfigId, value: bool) {
    let _ = catch_unwind(AssertUnwindSafe(|| {
        if user == 0 {
            return;
        }
        let this = unsafe { &*(user as *const GarageLensMod) };
        let snap = {
            let mut c = this.cfg.lock().unwrap_or_else(|e| e.into_inner());
            c.portraits = value;
            *c
        };
        this.push_config(snap);
    }));
}

unsafe extern "C" fn on_standouts_change(user: usize, _id: ConfigId, value: bool) {
    let _ = catch_unwind(AssertUnwindSafe(|| {
        if user == 0 {
            return;
        }
        let this = unsafe { &*(user as *const GarageLensMod) };
        let snap = {
            let mut c = this.cfg.lock().unwrap_or_else(|e| e.into_inner());
            c.standouts = value;
            *c
        };
        this.push_config(snap);
    }));
}

unsafe extern "C" fn on_auto_venturas_change(user: usize, _id: ConfigId, value: bool) {
    let _ = catch_unwind(AssertUnwindSafe(|| {
        if user == 0 {
            return;
        }
        let this = unsafe { &*(user as *const GarageLensMod) };
        let snap = {
            let mut c = this.cfg.lock().unwrap_or_else(|e| e.into_inner());
            c.auto_venturas = value;
            *c
        };
        this.push_config(snap);
    }));
}

unsafe extern "C" fn on_left_pct_change(user: usize, _id: ConfigId, value: i64) {
    let _ = catch_unwind(AssertUnwindSafe(|| {
        if user == 0 {
            return;
        }
        let this = unsafe { &*(user as *const GarageLensMod) };
        let snap = {
            let mut c = this.cfg.lock().unwrap_or_else(|e| e.into_inner());
            c.left_pct = value.clamp(0, 95) as i32;
            *c
        };
        this.push_config(snap);
    }));
}

unsafe extern "C" fn on_top_pct_change(user: usize, _id: ConfigId, value: i64) {
    let _ = catch_unwind(AssertUnwindSafe(|| {
        if user == 0 {
            return;
        }
        let this = unsafe { &*(user as *const GarageLensMod) };
        let snap = {
            let mut c = this.cfg.lock().unwrap_or_else(|e| e.into_inner());
            c.top_pct = value.clamp(0, 95) as i32;
            *c
        };
        this.push_config(snap);
    }));
}

unsafe extern "C" fn on_width_pct_change(user: usize, _id: ConfigId, value: i64) {
    let _ = catch_unwind(AssertUnwindSafe(|| {
        if user == 0 {
            return;
        }
        let this = unsafe { &*(user as *const GarageLensMod) };
        let snap = {
            let mut c = this.cfg.lock().unwrap_or_else(|e| e.into_inner());
            c.width_pct = value.clamp(13, 32) as i32;
            *c
        };
        this.push_config(snap);
    }));
}

fn decode_png_rgba(path: &Path) -> Option<(u32, u32, Vec<u8>)> {
    let file = File::open(path).ok()?;
    let mut decoder = png::Decoder::new_with_limits(
        BufReader::new(file),
        png::Limits {
            bytes: 64 * 1024 * 1024,
        },
    );
    decoder.set_transformations(png::Transformations::EXPAND | png::Transformations::STRIP_16);
    let mut reader = decoder.read_info().ok()?;
    let (w, h) = {
        let info = reader.info();
        (info.width, info.height)
    };
    if !(32..=4096).contains(&w) || !(32..=4096).contains(&h) {
        return None;
    }
    let buf_size = reader.output_buffer_size()?;
    let mut raw = vec![0u8; buf_size];
    let frame = reader.next_frame(&mut raw).ok()?;
    if frame.width != w || frame.height != h || frame.bit_depth != png::BitDepth::Eight {
        return None;
    }
    let pixels = (w as usize).checked_mul(h as usize)?;
    let rgba_len = pixels.checked_mul(4)?;
    let src = &raw[..frame.buffer_size()];
    let rgba = match frame.color_type {
        png::ColorType::Rgba => {
            if src.len() != rgba_len {
                return None;
            }
            src.to_vec()
        }
        png::ColorType::Rgb => {
            if src.len() != pixels.checked_mul(3)? {
                return None;
            }
            let mut out = Vec::with_capacity(rgba_len);
            for chunk in src.chunks_exact(3) {
                out.extend_from_slice(&[chunk[0], chunk[1], chunk[2], 0xFF]);
            }
            out
        }
        png::ColorType::Grayscale => {
            if src.len() != pixels {
                return None;
            }
            let mut out = Vec::with_capacity(rgba_len);
            for &g in src {
                out.extend_from_slice(&[g, g, g, 0xFF]);
            }
            out
        }
        png::ColorType::GrayscaleAlpha => {
            if src.len() != pixels.checked_mul(2)? {
                return None;
            }
            let mut out = Vec::with_capacity(rgba_len);
            for chunk in src.chunks_exact(2) {
                out.extend_from_slice(&[chunk[0], chunk[0], chunk[0], chunk[1]]);
            }
            out
        }
        png::ColorType::Indexed => return None,
    };
    Some((w, h, rgba))
}

unsafe extern "C" fn decode_png_ffi(
    path: *const c_char,
    alloc: PngAllocFn,
    user: *mut c_void,
) -> bool {
    catch_unwind(AssertUnwindSafe(|| {
        if path.is_null() {
            return false;
        }
        let bytes = unsafe { CStr::from_ptr(path) }.to_bytes();
        let path = Path::new(std::ffi::OsStr::from_bytes(bytes));
        let Some((w, h, rgba)) = decode_png_rgba(path) else {
            return false;
        };
        let mut out_ptr: *mut u8 = std::ptr::null_mut();
        if !unsafe { alloc(user, w, h, &mut out_ptr) } || out_ptr.is_null() {
            return false;
        }
        unsafe { std::ptr::copy_nonoverlapping(rgba.as_ptr(), out_ptr, rgba.len()) };
        true
    }))
    .unwrap_or(false)
}

impl NativeMod for GarageLensMod {
    const HAS_OVERLAY: bool = true;

    fn init(host: Host) -> Result<Self, String> {
        let mod_dir = CString::new(host.mod_dir()).unwrap_or_default();
        let data_dir = CString::new(host.data_dir()).unwrap_or_default();
        unsafe {
            garage_lens_set_dirs(mod_dir.as_ptr(), data_dir.as_ptr());
            garage_lens_set_host(host.raw());
            garage_lens_set_png_decoder(decode_png_ffi);
        }

        Ok(Self {
            bridge: ViseBridgeMod::build(
                host,
                "garage-lens",
                Some(garage_lens_vise_plugin_init),
                Some(garage_lens_vise_plugin_shutdown),
                Some("scripts"),
                None,
            ),
            cfg: Mutex::new(LensConfig::default()),
        })
    }

    fn register(&self, host: Host) -> Result<(), String> {
        let user = std::ptr::from_ref(self) as usize;
        let _ = host
            .actions()
            .action("toggle_enabled", "Toggle Garage Lens")
            .description("Enables or disables the Garage Lens vehicle preview card.")
            .default_key(KeyChord::new(VK_L, MOD_CTRL | MOD_SHIFT))
            .consume(false)
            .on_trigger(on_toggle_enabled, user);

        let cfg = host.config();
        let mut snap = LensConfig::default();
        if let Some(id) = cfg.register_bool(
            "use_portraits",
            "Use Studio portraits",
            "Prefer Studio artwork for the vehicle card. AutomaticSnapshots is a separate INI option.",
            snap.portraits,
            Some(on_portraits_change),
            user,
        ) {
            snap.portraits = cfg.get_bool(id);
        }
        if let Some(id) = cfg.register_bool(
            "standouts",
            "Special edition badges",
            "Shows standout edition art when portraits are enabled.",
            snap.standouts,
            Some(on_standouts_change),
            user,
        ) {
            snap.standouts = cfg.get_bool(id);
        }
        if let Some(id) = cfg.register_bool(
            "auto_venturas",
            "Auto Venturas edition",
            "Automatically switches preview art for Venturas vehicles.",
            snap.auto_venturas,
            Some(on_auto_venturas_change),
            user,
        ) {
            snap.auto_venturas = cfg.get_bool(id);
        }
        if let Some(id) = cfg.register_int(
            "left_percent",
            "Horizontal position (%)",
            "Left offset of the preview card as a percentage of viewport width.",
            i64::from(snap.left_pct),
            0,
            95,
            1,
            Some(on_left_pct_change),
            user,
        ) {
            snap.left_pct = cfg.get_int(id).clamp(0, 95) as i32;
        }
        if let Some(id) = cfg.register_int(
            "top_percent",
            "Vertical position (%)",
            "Top offset of the preview card as a percentage of viewport height.",
            i64::from(snap.top_pct),
            0,
            95,
            1,
            Some(on_top_pct_change),
            user,
        ) {
            snap.top_pct = cfg.get_int(id).clamp(0, 95) as i32;
        }
        if let Some(id) = cfg.register_int(
            "width_percent",
            "Card width (%)",
            "Width of the preview card as a percentage of viewport width.",
            i64::from(snap.width_pct),
            13,
            32,
            1,
            Some(on_width_pct_change),
            user,
        ) {
            snap.width_pct = cfg.get_int(id).clamp(13, 32) as i32;
        }
        *self.cfg.lock().unwrap_or_else(|e| e.into_inner()) = snap;
        self.push_config(snap);

        self.bridge.register_bridge();
        Ok(())
    }

    fn overlay(&self, surface: &Overlay) {
        unsafe { garage_lens_draw_overlay(surface as *const Overlay) };
    }

    fn shutdown(&self) {
        self.bridge.shutdown_bridge();
    }
}

declare_mod!(GarageLensMod);

#[cfg(test)]
mod tests {
    use super::decode_png_rgba;
    use std::fs::File;
    use std::path::Path;

    fn write_png(
        path: &Path,
        w: u32,
        h: u32,
        color: png::ColorType,
        depth: png::BitDepth,
        palette: Option<&[u8]>,
        trns: Option<&[u8]>,
        data: &[u8],
    ) {
        let file = File::create(path).unwrap();
        let mut enc = png::Encoder::new(file, w, h);
        enc.set_color(color);
        enc.set_depth(depth);
        if let Some(p) = palette {
            enc.set_palette(p.to_vec());
        }
        if let Some(t) = trns {
            enc.set_trns(t.to_vec());
        }
        let mut writer = enc.write_header().unwrap();
        writer.write_image_data(data).unwrap();
    }

    #[test]
    fn decodes_all_png_color_types_to_rgba8() {
        let dir = std::env::temp_dir().join(format!("garage-lens-png-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(&dir).unwrap();

        // 1. RGBA8
        let p = dir.join("rgba.png");
        let px = [10u8, 20, 30, 40].repeat(32 * 32);
        write_png(&p, 32, 32, png::ColorType::Rgba, png::BitDepth::Eight, None, None, &px);
        let (w, h, out) = decode_png_rgba(&p).unwrap();
        assert_eq!((w, h), (32, 32));
        assert_eq!(&out[..4], &[10, 20, 30, 40]);

        // 2. RGB8 -> RGBA8 with 0xFF alpha
        let p = dir.join("rgb.png");
        let px = [11u8, 22, 33].repeat(32 * 32);
        write_png(&p, 32, 32, png::ColorType::Rgb, png::BitDepth::Eight, None, None, &px);
        let (_, _, out) = decode_png_rgba(&p).unwrap();
        assert_eq!(&out[..4], &[11, 22, 33, 255]);

        // 3. Grayscale8 -> RGBA8
        let p = dir.join("gray.png");
        let px = vec![77u8; 32 * 32];
        write_png(&p, 32, 32, png::ColorType::Grayscale, png::BitDepth::Eight, None, None, &px);
        let (_, _, out) = decode_png_rgba(&p).unwrap();
        assert_eq!(&out[..4], &[77, 77, 77, 255]);

        // 4. GrayscaleAlpha8 -> RGBA8
        let p = dir.join("ga.png");
        let px = [88u8, 99].repeat(32 * 32);
        write_png(&p, 32, 32, png::ColorType::GrayscaleAlpha, png::BitDepth::Eight, None, None, &px);
        let (_, _, out) = decode_png_rgba(&p).unwrap();
        assert_eq!(&out[..4], &[88, 88, 88, 99]);

        // 5. Indexed palette + tRNS -> RGBA8
        let p = dir.join("pal.png");
        let px = vec![0u8; 32 * 32];
        write_png(
            &p,
            32,
            32,
            png::ColorType::Indexed,
            png::BitDepth::Eight,
            Some(&[100, 150, 200]),
            Some(&[128]),
            &px,
        );
        let (_, _, out) = decode_png_rgba(&p).unwrap();
        assert_eq!(&out[..4], &[100, 150, 200, 128]);

        // 6. 16-bit RGBA -> stripped to 8-bit RGBA
        let p = dir.join("rgba16.png");
        let px = [0x12u8, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE, 0xF0].repeat(32 * 32);
        write_png(&p, 32, 32, png::ColorType::Rgba, png::BitDepth::Sixteen, None, None, &px);
        let (_, _, out) = decode_png_rgba(&p).unwrap();
        assert_eq!(&out[..4], &[0x12, 0x56, 0x9A, 0xDE]);

        // 7. Too small (< 32) rejected
        let p = dir.join("small.png");
        let px = [1u8, 2, 3, 4].repeat(16 * 16);
        write_png(&p, 16, 16, png::ColorType::Rgba, png::BitDepth::Eight, None, None, &px);
        assert!(decode_png_rgba(&p).is_none());

        // 8. Invalid file rejected
        let p = dir.join("bad.png");
        std::fs::write(&p, b"not a png").unwrap();
        assert!(decode_png_rgba(&p).is_none());

        let _ = std::fs::remove_dir_all(&dir);
    }
}
