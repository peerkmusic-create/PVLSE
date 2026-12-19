// SPDX-License-Identifier: GPL-3.0-only
// Original procedural kit. The slot order is the interface of the OpenRB drum voices.
use orb_engine::samples::{NAMES_808, NAMES_909, Sample, SampleSet};
use std::f64::consts::TAU;

fn voice(name: &str, index: usize, nine: bool) -> Sample {
    let n = name.to_ascii_lowercase();
    let suffix = n
        .as_bytes()
        .last()
        .and_then(|b| (*b as char).to_digit(10))
        .unwrap_or(1) as f64;
    let (length, decay) = match n.as_str() {
        "ch" | "chh" => (0.18, 0.029),
        "oh" | "ohh" => (0.88, 0.16),
        "cy" | "ccy" | "rcy" => (2.0, 0.36),
        _ if n.starts_with("bd") => (1.3, if nine { 0.16 } else { 0.25 }),
        _ if n.starts_with("sd") || n.starts_with('n') => (0.48, 0.072),
        "cp" | "hc" if nine || n == "cp" => (0.42, 0.067),
        "rs" | "cl" => (0.13, 0.017),
        _ => (0.7, 0.125),
    };
    let mut rng = (index as u32 + 107) * 991;
    let mut prev = 0.0;
    let mut slow = 0.0;
    let pitch = if nine { 54.0 } else { 48.0 };
    let frames = (length * 44100.0) as usize;
    let mut pcm = Vec::with_capacity(frames);
    for i in 0..frames {
        let t = i as f64 / 44100.0;
        rng = rng.wrapping_mul(1664525).wrapping_add(1013904223);
        let noise = rng as f64 / u32::MAX as f64 * 2.0 - 1.0;
        let high = (noise - prev) * 0.52;
        slow += 0.24 * (noise - slow);
        prev = noise;
        let sine = |f: f64| (TAU * f * t).sin();
        let body = if n.starts_with("bd") {
            let f = pitch + (suffix - 1.0) * 2.1;
            let phase = TAU * (f * t + (if nine { 3.8 } else { 2.3 }) * (1.0 - (-t / 0.019).exp()));
            0.89 * phase.sin() + 0.12 * high * (-t / 0.006).exp()
        } else if n.starts_with("sdn") || n.starts_with('n') {
            0.76 * high + 0.35 * slow
        } else if n.starts_with("sd") {
            0.49 * sine(158.0 + suffix * 7.0) + 0.19 * sine(306.0) + 0.43 * high
        } else if ["ch", "chh", "oh", "ohh", "cy", "ccy", "rcy"].contains(&n.as_str()) {
            let metal = [2053.0, 3127.0, 4211.0, 5471.0, 7039.0, 8069.0]
                .iter()
                .map(|&f| sine(f + if nine { 97.0 } else { 0.0 }).signum())
                .sum::<f64>()
                / 6.0;
            0.49 * metal + 0.43 * high + if n == "rcy" { 0.23 * sine(1149.0) } else { 0.0 }
        } else if n == "cp" || (nine && n == "hc") {
            let burst = if t < 0.033 {
                (-(t % 0.011) / 0.0035).exp()
            } else {
                0.52
            };
            (0.94 * noise - slow) * burst
        } else if n == "cb" {
            0.43 * sine(539.0).signum() + 0.32 * sine(811.0).signum()
        } else if n == "rs" || n == "cl" {
            0.48 * sine(514.0) + 0.34 * sine(1653.0) + 0.1 * high
        } else if n == "ma" {
            0.76 * high
        } else {
            let f = match n.as_str() {
                "lc" | "lt" => 100.0,
                "mc" | "mt" => 149.0,
                _ => 215.0,
            };
            (TAU * (f * t + 1.1 * (1.0 - (-t / 0.025).exp()))).sin() * 0.79 + 0.12 * sine(f * 1.52)
        };
        let attack = (i as f64 / 12.0).min(1.0);
        pcm.push((body * (-t / decay).exp() * attack * 26800.0).clamp(-32767.0, 32767.0) as i16);
    }
    Sample::from_audio(&pcm)
}
pub fn make() -> SampleSet {
    let mut sounds: Vec<_> = NAMES_808
        .iter()
        .enumerate()
        .map(|(i, n)| voice(n, i, false))
        .collect();
    sounds.push(Sample::from_audio(&[0]));
    sounds.extend(
        NAMES_909
            .iter()
            .enumerate()
            .map(|(i, n)| voice(n, i + 25, true)),
    );
    SampleSet::from_samples(sounds)
}
