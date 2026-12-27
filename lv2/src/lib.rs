// Copyright (C) 2020-2026 Dave Mollen
// From dm-Repeat, https://github.com/davemollen/dm-Repeat
// Modified in 2026 for the LoopPad, Copyright (C) 2026 Robert Amstadt
// SPDX-License-Identifier: GPL-3.0-only

extern crate lv2;
extern crate repeat;
use lv2::prelude::*;
use repeat::{Bypass, Repeat};

#[derive(PortCollection)]
struct Ports {
  freq: InputPort<InPlaceControl>,
  repeats: InputPort<InPlaceControl>,
  feedback: InputPort<InPlaceControl>,
  skew: InputPort<InPlaceControl>,
  limiter: InputPort<InPlaceControl>,
  in_l: InputPort<InPlaceAudio>,
  in_r: InputPort<InPlaceAudio>,
  out_l: OutputPort<InPlaceAudio>,
  out_r: OutputPort<InPlaceAudio>,
  enabled: InputPort<InPlaceControl>,
}

#[uri("http://looperlative.com/plugins/stereo_repeat")]
struct StereoRepeat {
  repeat: Repeat,
  bypass: Bypass,
  is_initialized: bool,
}

impl Plugin for StereoRepeat {
  // Tell the framework which ports this plugin has.
  type Ports = Ports;

  // We don't need any special host features; We can leave them out.
  type InitFeatures = ();
  type AudioFeatures = ();

  // Create a new instance of the plugin; Trivial in this case.
  fn new(plugin_info: &PluginInfo, _features: &mut ()) -> Option<Self> {
    let sample_rate = plugin_info.sample_rate() as f32;

    Some(Self {
      repeat: Repeat::new(sample_rate),
      bypass: Bypass::new(sample_rate),
      is_initialized: false,
    })
  }

  /// Reset the internal state of the plugin.
  fn activate(&mut self, _features: &mut Self::InitFeatures) {
    self.repeat.reset();
    self.bypass.reset();
    self.is_initialized = false;
  }

  // Process a chunk of audio. The audio ports are dereferenced to slices, which the plugin
  // iterates over.
  fn run(&mut self, ports: &mut Ports, _features: &mut (), _sample_count: u32) {
    self.bypass.set_enabled(ports.enabled.get() == 0., || {
      self.repeat.reset();
      self.is_initialized = false;
    });

    let inputs = ports.in_l.iter().zip(ports.in_r.iter());
    let outputs = ports.out_l.iter().zip(ports.out_r.iter());

    if self.bypass.is_done_activating() {
      // Both inputs are read before either output is written, here and below, because a host may
      // use the same buffer for an input and an output.
      for ((in_l, in_r), (out_l, out_r)) in inputs.zip(outputs) {
        let (left, right) = (in_l.get(), in_r.get());
        out_l.set(left);
        out_r.set(right);
      }
      return;
    }

    let time = (ports.freq.get()).recip() * 1000.;
    let repeats = ports.repeats.get() as usize;
    let feedback = ports.feedback.get() * 0.01;
    let skew = ports.skew.get() * 0.01;
    let limiter = ports.limiter.get() == 1.;

    if !self.is_initialized {
      self.repeat.initialize_params(time, repeats, feedback, skew);
      self.is_initialized = true;
    }

    for ((in_l, in_r), (out_l, out_r)) in inputs.zip(outputs) {
      let dry = [in_l.get(), in_r.get()];
      let wet = self
        .repeat
        .process(dry, time, repeats, feedback, skew, limiter);
      let [left, right] = self.bypass.process(dry, wet);
      out_l.set(left);
      out_r.set(right);
    }
  }
}

// Generate the plugin descriptor function which exports the plugin to the outside world.
lv2_descriptors!(StereoRepeat);
