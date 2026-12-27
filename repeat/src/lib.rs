// Copyright (C) 2020-2026 Dave Mollen
// From dm-Repeat, https://github.com/davemollen/dm-Repeat
// Modified in 2026 for the LoopPad, Copyright (C) 2026 Robert Amstadt
// SPDX-License-Identifier: GPL-3.0-only

mod bypass;
mod delay_line;
mod delay_line_read;
mod shared {
  pub mod float_ext;
  pub mod macros;
}
mod limiter;
mod ramp;
pub use bypass::Bypass;
use {
  delay_line::DelayLine, delay_line_read::DelayLineRead, limiter::Limiter, ramp::Ramp,
  shared::float_ext::FloatExt, std::f32, std::f32::consts::FRAC_PI_2,
};

pub const MAX_REPEATS: usize = 32;
const CROSSFADE_FREQUENCY: f32 = 5.;

#[derive(PartialEq, Clone, Copy)]
pub struct Params {
  repeats: usize,
  time: f32,
  feedback: f32,
  skew: f32,
}

pub struct Repeat {
  delay_lines: [DelayLine; 2],
  active_index: usize,
  repeats: [DelayLineRead; 2],
  ramp: Ramp,
  limiter: Limiter,
}

impl Repeat {
  pub fn new(sample_rate: f32) -> Self {
    Self {
      delay_lines: [0, 1].map(|_| DelayLine::new(sample_rate as usize * 10, sample_rate)),
      active_index: 0,
      repeats: [DelayLineRead::new(), DelayLineRead::new()],
      ramp: Ramp::new(sample_rate, CROSSFADE_FREQUENCY),
      limiter: Limiter::new(sample_rate, 2., 10., 40., 0.966051),
    }
  }

  pub fn reset(&mut self) {
    self.delay_lines.iter_mut().for_each(DelayLine::reset);
    self.active_index = 0;
    self.ramp.reset();
    self.limiter.reset();
  }

  pub fn initialize_params(&mut self, time: f32, repeats: usize, feedback: f32, skew: f32) {
    self.repeats[self.active_index].initialize(time, repeats, feedback, skew)
  }

  pub fn process(
    &mut self,
    input: [f32; 2],
    time: f32,
    repeats: usize,
    feedback: f32,
    skew: f32,
    limiter: bool,
  ) -> [f32; 2] {
    let repeated = self.repeat(input, time, repeats, feedback, skew);
    self.delay_lines[0].write(input[0]);
    self.delay_lines[1].write(input[1]);
    self.limiter.process(repeated, limiter)
  }

  fn crossfade(&mut self, input: [f32; 2]) -> [f32; 2] {
    let ramp = self.ramp.process();
    let mix_factor = ramp.cubic_spline_curve();

    let a = self.repeats[0].process(input, &self.delay_lines);
    let b = self.repeats[1].process(input, &self.delay_lines);
    [0, 1].map(|channel| {
      if self.active_index == 1 {
        a[channel].mix(b[channel], mix_factor)
      } else {
        b[channel].mix(a[channel], mix_factor)
      }
    })
  }

  fn repeat(
    &mut self,
    input: [f32; 2],
    time: f32,
    repeats: usize,
    feedback: f32,
    skew: f32,
  ) -> [f32; 2] {
    let current_params = Params {
      repeats,
      time,
      feedback,
      skew,
    };

    let parameters_have_changed = current_params != self.repeats[self.active_index].get_params();

    match (parameters_have_changed, self.ramp.is_finished()) {
      (false, true) => self.repeats[self.active_index].process(input, &self.delay_lines),
      (true, true) => {
        self.active_index = self.active_index + 1 & 1;
        self.repeats[self.active_index].initialize(time, repeats, feedback, skew);
        self.ramp.start();
        self.crossfade(input)
      }
      _ => self.crossfade(input),
    }
  }
}

#[cfg(test)]
mod tests {
  use super::Params;

  #[test]
  fn next_and_previous_parameters_equality() {
    assert!(
      Params {
        repeats: 4,
        time: 200.,
        feedback: 0.,
        skew: 0.,
      } == Params {
        repeats: 4,
        time: 200.,
        feedback: 0.,
        skew: 0.,
      }
    );

    assert!(
      Params {
        repeats: 4,
        time: 200.,
        feedback: 0.,
        skew: 0.,
      } != Params {
        repeats: 4,
        time: 1000.,
        feedback: 0.,
        skew: 0.,
      }
    );

    assert!(
      Params {
        repeats: 8,
        time: 200.,
        feedback: 0.,
        skew: 0.,
      } != Params {
        repeats: 4,
        time: 1000.,
        feedback: 0.,
        skew: 0.,
      }
    );
  }
}
