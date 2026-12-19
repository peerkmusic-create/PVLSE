// SPDX-License-Identifier: GPL-3.0-only
use orb_engine::{comp, delay, dist, load, pcf, tb303, tr808, tr909};
use orb_engine::{
    frame::{Devices, Engine, NoteClock},
    samples::SampleSet,
    song::Device,
    tables::Tables,
};
use std::{
    ptr, slice,
    sync::{Arc, OnceLock},
};
#[path = "kit.rs"]
mod kit;
pub struct Circuit {
    engine: Engine,
    doc: rbs::Song,
}
fn defaults() -> rbs::Song {
    let mut s = rbs::Song::empty();
    // RBS stores performance data; a classic host resolves its own factory kit.
    s.glob.mod_name = "Standard ReBirth".into();
    s.usri.window_title = "Circuit 338".into();
    s.mixer.master = 88;
    for (i, c) in s.mixer.channels.iter_mut().enumerate() {
        c.level = [83, 65, 91, 82][i];
        c.pan = [59, 69, 64, 64][i];
        c.delay_send = [15, 25, 0, 8][i];
    }
    for (i, b) in s.tb303.iter_mut().enumerate() {
        b.params.copy_from_slice(&tb303::DEFAULT_PARAMS[..9]);
        b.params[3] = [53, 73][i];
        b.params[4] = [82, 76][i];
        b.params[5] = [66, 47][i];
        b.params[8] = i as u8;
        for (p, pat) in b.patterns.iter_mut().take(4).enumerate() {
            pat.shuffle = 1;
            for (j, st) in pat.steps.iter_mut().enumerate() {
                let hits = if i == 0 { 0x536d_u16 } else { 0x448a };
                st.rest = ((((hits.rotate_left((2 * p) as u32)) >> j) & 1) == 0) as u8;
                st.note = [0, 0, 7, 3, 0, 10, 7, 5][(j + 3 * p + 2 * i) % 8];
                st.up = (i == 1 && j % 3 != 0) as u8;
                st.slide = (j % 5 == 2) as u8;
                st.accent = (j % 4 == 0 || j == 11) as u8;
            }
        }
    }
    s.tr808.params.copy_from_slice(&tr808::DEFAULT_PARAMS[..29]);
    s.tr909.params.copy_from_slice(&tr909::DEFAULT_PARAMS[..30]);
    for p in 0..4 {
        for j in 0..16 {
            let a = &mut s.tr808.patterns[p].steps[j];
            a[1] = (j % 4 == 0) as u8;
            a[7] = (j == 4 || j == 12) as u8;
            a[11] = (j % 2 == 0) as u8;
            a[6] = (j == 7 + p || j == 15) as u8;
            let b = &mut s.tr909.patterns[p].steps[j];
            b[8] = (j % 2 == 1) as u8;
            b[9] = (j % 4 == 2) as u8;
            b[2] = (j == 12 || j == 3 + p) as u8;
            b[3] = (j == 11 + p) as u8;
        }
    }
    s.delay.values.copy_from_slice(&delay::DEFAULTS[..5]);
    s.dist.values.copy_from_slice(&dist::DEFAULTS[..3]);
    s.pcf.values.copy_from_slice(&pcf::DEFAULTS[..7]);
    s.comp.values.copy_from_slice(&comp::DEFAULTS[..3]);
    s
}
fn checked(mut s: rbs::Song) -> Option<rbs::Song> {
    if s.head.major != 4 || s.head.minor > 2 {
        return None;
    }
    for b in &mut s.tb303 {
        for p in &mut b.patterns {
            p.length = p.length.clamp(1, 16);
            for n in &mut p.steps {
                n.note = n.note.min(12)
            }
        }
    }
    for b in [&mut s.tr808, &mut s.tr909] {
        for p in &mut b.patterns {
            p.length = p.length.clamp(1, 16);
        }
    }
    for b in &mut s.tb303 {
        for v in &mut b.params {
            *v = (*v).min(127)
        }
        b.params[1] %= 32;
    }
    for b in [&mut s.tr808, &mut s.tr909] {
        for v in &mut b.params {
            *v = (*v).min(127)
        }
        b.params[1] %= 32;
    }
    for b in [&mut s.delay, &mut s.dist, &mut s.pcf, &mut s.comp] {
        for v in &mut b.values {
            *v = (*v).min(127)
        }
    }
    s.pcf.values[4] = s.pcf.values[4].min(54);
    s.delay.values[1] = s.delay.values[1].clamp(1, 32);
    s.mixer.pcf_id = s.mixer.pcf_id.min(4);
    s.mixer.comp_id = s.mixer.comp_id.min(5);
    for t in &mut s.tracks[7].events {
        if t.ctrl == 4 {
            t.value = t.value.min(54)
        }
    }
    Some(s)
}
// Convert legacy song metadata, all four banks and the nine automation tracks to RBS 4.2.
fn upgrade(e: &orb_engine::song::Song, mut s: rbs::Song) -> rbs::Song {
    s.head.major = 4;
    s.head.minor = 2;
    s.head.revision = 0;
    s.glob.mod_name = e.mod_name.clone();
    s.glob.tempo = e.globals.tempo;
    s.glob.song_mode = e.globals.song_mode;
    s.glob.vintage = e.globals.vintage;
    s.glob.loop_on = e.globals.loop_on;
    s.glob.loop_start = e.globals.loop_start;
    s.glob.loop_end = e.globals.loop_end;
    s.glob.shuffle = e.globals.shuffle;
    s.mixer.master = e.mixer.master;
    s.mixer.pcf_id = e.mixer.pcf_id;
    s.mixer.comp_id = e.mixer.comp_id;
    for (out, ch) in s.mixer.channels.iter_mut().zip(e.mixer.channels.iter()) {
        *out = rbs::MixChannel {
            enabled: ch.enabled,
            level: ch.level,
            pan: ch.pan,
            delay_send: ch.delay_send,
            dist: ch.dist,
        };
    }
    for (a, b) in s.tb303.iter_mut().zip(&e.tb303) {
        a.params.copy_from_slice(&b.params[..9]);
        for (x, y) in a.patterns.iter_mut().zip(&b.patterns) {
            x.length = y.length;
            x.shuffle = y.shuffle;
            for (m, n) in x.steps.iter_mut().zip(y.steps) {
                *m = rbs::Step303 {
                    note: n.note,
                    rest: n.rest,
                    slide: n.slide,
                    accent: n.accent,
                    up: n.up,
                    down: n.down,
                    flags_hi: 0,
                };
            }
        }
    }
    s.tr808.params.copy_from_slice(&e.tr808.params[..29]);
    s.tr909.params.copy_from_slice(&e.tr909.params[..30]);
    for (a, b) in [
        (&mut s.tr808, &e.tr808.patterns),
        (&mut s.tr909, &e.tr909.patterns),
    ] {
        for (x, y) in a.patterns.iter_mut().zip(b) {
            x.length = y.length;
            x.shuffle = y.shuffle;
            x.steps = y.steps;
        }
    }
    s.delay.values.copy_from_slice(&e.delay.params[..5]);
    s.dist.values.copy_from_slice(&e.dist.params[..3]);
    s.pcf.values.copy_from_slice(&e.pcf.params[..7]);
    s.comp.values.copy_from_slice(&e.comp.params[..3]);
    for (a, b) in s.tracks.iter_mut().zip(&e.tracks) {
        a.events = b
            .iter()
            .map(|n| rbs::Event {
                pos: n.tick as u32 / 24,
                ctrl: n.ctrl,
                value: n.value,
            })
            .collect();
    }
    s
}
fn read_doc(data: &[u8]) -> Option<rbs::Song> {
    if rbs::rb1x::is_1x(data) {
        let e = load::convert_1x(&rbs::rb1x::Song1x::parse(data).ok()?).ok()?;
        return checked(upgrade(&e, rbs::Song::empty()));
    }
    let s = checked(rbs::Song::parse(data).ok()?)?;
    if s.head.minor < 2 {
        let e = load::convert(&s).ok()?;
        checked(upgrade(&e, s))
    } else {
        Some(s)
    }
}
fn default_kit() -> Arc<SampleSet> {
    static KIT: OnceLock<Arc<SampleSet>> = OnceLock::new();
    KIT.get_or_init(|| Arc::new(kit::make())).clone()
}
fn make(doc: rbs::Song) -> Option<Circuit> {
    static TABLES: OnceLock<Arc<Tables>> = OnceLock::new();
    let tables = TABLES.get_or_init(|| Arc::new(Tables::new())).clone();
    let samples = default_kit();
    let mut engine = Engine::new(tables, Devices::implemented(Some(samples)));
    engine.load(&load::convert(&doc).ok()?).ok()?;
    engine.set_loop_on(0);
    Some(Circuit { engine, doc })
}
#[unsafe(no_mangle)]
pub extern "C" fn pc338_open(data: *const u8, len: usize) -> *mut Circuit {
    let doc = if data.is_null() {
        Some(defaults())
    } else if len > 0 && len <= 16 * 1024 * 1024 {
        read_doc(unsafe { slice::from_raw_parts(data, len) })
    } else {
        None
    };
    std::panic::catch_unwind(|| doc.and_then(make))
        .ok()
        .flatten()
        .map_or(ptr::null_mut(), |x| Box::into_raw(Box::new(x)))
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pc338_close(p: *mut Circuit) {
    if !p.is_null() {
        drop(unsafe { Box::from_raw(p) })
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn pc338_save(p: &Circuit, len: &mut usize) -> *mut u8 {
    if let Ok(v) = p.doc.write() {
        let b = v.into_boxed_slice();
        *len = b.len();
        Box::into_raw(b) as *mut u8
    } else {
        *len = 0;
        ptr::null_mut()
    }
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pc338_free(p: *mut u8, len: usize) {
    if !p.is_null() {
        drop(unsafe { Box::from_raw(ptr::slice_from_raw_parts_mut(p, len)) })
    }
}
fn slot(s: &mut rbs::Song, dev: u8, c: u8) -> Option<&mut u8> {
    let i = c as usize;
    match dev {
        0 => match c {
            0 => Some(&mut s.mixer.master),
            1 => Some(&mut s.mixer.comp_id),
            2 => Some(&mut s.mixer.pcf_id),
            5..=27 => {
                let ch = s.mixer.channels.get_mut((i - 5) / 6)?;
                match (i - 5) % 6 {
                    0 => Some(&mut ch.enabled),
                    1 => Some(&mut ch.level),
                    2 => Some(&mut ch.pan),
                    3 => Some(&mut ch.delay_send),
                    4 => Some(&mut ch.dist),
                    _ => None,
                }
            }
            _ => None,
        },
        1 | 2 => s.tb303[dev as usize - 1].params.get_mut(i),
        3 => s.tr808.params.get_mut(i),
        4 => s.tr909.params.get_mut(i),
        5 => s.delay.values.get_mut(i),
        6 => s.dist.values.get_mut(i),
        7 => s.pcf.values.get_mut(i),
        8 => s.comp.values.get_mut(i),
        9 => match c {
            0 => Some(&mut s.glob.shuffle),
            1 => Some(&mut s.glob.vintage),
            2 => Some(&mut s.glob.song_mode),
            _ => None,
        },
        _ => None,
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn pc338_get(p: &mut Circuit, d: u8, c: u8) -> i32 {
    slot(&mut p.doc, d, c).map_or(0, |v| *v as i32)
}
#[unsafe(no_mangle)]
pub extern "C" fn pc338_set(p: &mut Circuit, d: u8, c: u8, v: u8) {
    if let Some(b) = slot(&mut p.doc, d, c) {
        *b = v;
    } else {
        return;
    }
    match d {
        0 if c < 3 => p.engine.mixer_global(c, v),
        0 => p.engine.mixer_channel((c - 5) / 6, (c - 5) % 6, v),
        9 => match c {
            0 => p.engine.set_shuffle(v),
            1 => p.engine.set_vintage(v),
            2 => p.engine.set_song_mode(v),
            _ => {}
        },
        _ => {
            if let Some(dev) = Device::from_id(d) {
                p.engine.device_param(dev, c, v)
            }
        }
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn pc338_pattern(p: &mut Circuit, d: u8, k: u8, buf: &mut [u8; 194], write: bool) {
    if !(1..=4).contains(&d) || k >= 32 {
        return;
    }
    let kx = k as usize;
    if d < 3 {
        let a = &mut p.doc.tb303[d as usize - 1].patterns[kx];
        if write {
            a.shuffle = buf[0] & 1;
            a.length = buf[1].clamp(1, 16);
            for (s, b) in a.steps.iter_mut().zip(buf[2..98].chunks_exact(6)) {
                s.note = b[0].min(12);
                s.slide = b[1] & 1;
                s.accent = b[2] & 1;
                s.up = b[3] & 1;
                s.down = b[4] & 1;
                s.rest = b[5] & 1;
            }
        } else {
            buf[0] = a.shuffle;
            buf[1] = a.length;
            for (s, b) in a.steps.iter().zip(buf[2..98].chunks_exact_mut(6)) {
                b.copy_from_slice(&[s.note, s.slide, s.accent, s.up, s.down, s.rest]);
            }
        }
    } else {
        let a = if d == 3 {
            &mut p.doc.tr808
        } else {
            &mut p.doc.tr909
        };
        let pat = &mut a.patterns[kx];
        if write {
            pat.shuffle = buf[0] & 1;
            pat.length = buf[1].clamp(1, 16);
            for (s, b) in pat.steps.iter_mut().zip(buf[2..].chunks_exact(12)) {
                s.copy_from_slice(b)
            }
        } else {
            buf[0] = pat.shuffle;
            buf[1] = pat.length;
            for (s, b) in pat.steps.iter().zip(buf[2..].chunks_exact_mut(12)) {
                b.copy_from_slice(s)
            }
        }
    }
    if write {
        p.engine.pattern(
            Device::ALL[d as usize],
            k,
            &buf[..if d < 3 { 98 } else { 194 }],
        );
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn pc338_clock(
    p: &mut Circuit,
    bpm: f64,
    ppq: f64,
    playing: bool,
    seek: bool,
    note: bool,
) {
    p.engine
        .set_tempo((bpm.clamp(10.0, 999.0) * 1000.0).round() as u32);
    if seek {
        p.engine.halt();
        p.engine.locate((ppq.max(0.0) * 192.0).floor() as u32);
        p.engine.set_position(ppq.max(0.0) * 192.0);
    }
    if playing && !note {
        if !p.engine.playing() {
            p.engine.play()
        }
    } else if p.engine.playing() {
        p.engine.halt()
    }
    p.engine.set_note_clock(if note {
        if playing {
            NoteClock::At(ppq * 192.0)
        } else {
            NoteClock::Run
        }
    } else {
        NoteClock::Off
    });
}
#[unsafe(no_mangle)]
pub extern "C" fn pc338_note(p: &mut Circuit, d: u8, n: u8, v: u8) {
    if (1..=4).contains(&d) {
        p.engine.live_note(Device::ALL[d as usize], n, v)
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn pc338_panic(p: &mut Circuit) {
    for d in &Device::ALL[1..5] {
        p.engine.live_notes_off(*d)
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn pc338_block(p: &mut Circuit, out: &mut [[f32; 6]; 64]) {
    let mut mix = [0i16; 128];
    let mut taps = [0f32; 256];
    p.engine.render_taps(&mut mix, 64, &mut taps);
    for i in 0..64 {
        out[i][0] = mix[2 * i] as f32 / 32768.0;
        out[i][1] = mix[2 * i + 1] as f32 / 32768.0;
        out[i][2..].copy_from_slice(&taps[4 * i..4 * i + 4]);
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn pc338_active(p: &Circuit, d: u8) -> i32 {
    if !(1..=4).contains(&d) {
        return 0;
    }
    p.engine.frame.devices.channels[d as usize - 1]
        .playing_pattern()
        .unwrap_or(0) as i32
}
#[unsafe(no_mangle)]
pub extern "C" fn pc338_step(p: &Circuit, d: u8) -> i32 {
    if !(1..=4).contains(&d) {
        return 0;
    }
    p.engine.frame.devices.channels[d as usize - 1].live()[[9, 9, 29, 30][d as usize - 1]] as i32
}
#[unsafe(no_mangle)]
pub extern "C" fn pc338_tempo(p: &Circuit) -> f64 {
    p.doc.glob.tempo as f64 / 1000.0
}
#[unsafe(no_mangle)]
pub extern "C" fn pc338_write_tempo(p: &mut Circuit, v: f64) {
    p.doc.glob.tempo = (v.clamp(10.0, 999.0) * 1000.0).round() as u32
}
// The RBS file stores 32 positions to a bar. A bar assignment edits only its pattern event.
#[unsafe(no_mangle)]
pub extern "C" fn pc338_bar(p: &Circuit, d: i32, bar: i32) -> i32 {
    if !(1..=4).contains(&d) || !(0..1000).contains(&bar) {
        return -1;
    }
    p.doc.tracks[d as usize]
        .events
        .iter()
        .rev()
        .find(|e| e.ctrl == 1 && e.pos == bar as u32 * 32)
        .map_or(-1, |e| e.value as i32)
}
#[unsafe(no_mangle)]
pub extern "C" fn pc338_assign(p: &mut Circuit, d: i32, bar: i32, pat: i32) {
    if !(1..=4).contains(&d) || !(0..1000).contains(&bar) || !(-1..32).contains(&pat) {
        return;
    }
    let pos = bar as u32 * 32;
    let events = &mut p.doc.tracks[d as usize].events;
    events.retain(|e| !(e.pos == pos && e.ctrl == 1));
    if pat >= 0 {
        let at = events.partition_point(|e| e.pos <= pos);
        events.insert(
            at,
            rbs::Event {
                pos,
                ctrl: 1,
                value: pat as u8,
            },
        );
    }
}

// Optional local kit. Read only the AIFF resources; the user's module is never executed.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pc338_read_kit(data: *const u8, len: usize) -> *mut Arc<SampleSet> {
    if data.is_null() || len == 0 || len > 32 * 1024 * 1024 {
        return ptr::null_mut();
    }
    std::panic::catch_unwind(|| {
        SampleSet::from_dll(unsafe { slice::from_raw_parts(data, len) }).ok()
    })
    .ok()
    .flatten()
    .map_or(ptr::null_mut(), |s| Box::into_raw(Box::new(Arc::new(s))))
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pc338_drop_kit(p: *mut Arc<SampleSet>) {
    if !p.is_null() {
        drop(unsafe { Box::from_raw(p) })
    }
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pc338_apply_kit(p: &mut Circuit, k: *const Arc<SampleSet>) {
    let kit = if k.is_null() {
        default_kit()
    } else {
        unsafe { (*k).clone() }
    };
    p.engine
        .set_samples(&kit, &mut orb_engine::samples::Retired::default());
}
