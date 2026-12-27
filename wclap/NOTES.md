# TS-M1N3

A WCLAP port of [TS-M1N3](https://github.com/GuitarML/TS-M1N3) by GuitarML (GPL-3.0, version 1.2.0). It is not an official build.

Build: `scripts/build-port.sh ../ts-m1n3` in `circuit-forge`, after
`git submodule update --init modules/{RTNeural,json,libsamplerate}` and the same for `modules/xsimd` in `modules/RTNeural`.

## What works

Tried by script in the kit's test page: all knobs, the foot switch, states with the editor open and after reopening, with the audio running
and suspended.

The sound was compared with the original, built natively with its own JUCE: 34 renders, switched on and off, with moving knobs, at 44.1 to
192 kHz with blocks of 1 to 1000 samples. These sources, also built natively, gave the same samples as the original with the first
correction below, before the resampler was changed. With it they are one sample later at 44.1 and 48 kHz. `module.wasm` differs from it by -104 dB or less, which is rounding.

## What was changed

- The network reads its three inputs as one vector of four. The fourth was memory behind the array: the original's sound depends on what
  happens to be there, and it doesn't repeat itself. Here it is zero, as it was meant to be.
- A parameter in a state that isn't a number gets its default.
- `myLookAndFeel`, which draws the knobs, is written anew: it named another author and no licence.
- Input samples that are no numbers become 0, and the rest is limited to +40 dBFS. In the original one such sample silenced the plugin for good.
  A reset clears networks and resampler.
- `Resampler.h` takes the place of `chowdsp::ResampledProcess`, which runs the network at 48 kHz: at 88.2 kHz and more that one dropped whole
  blocks. The converter is the same, libsamplerate. The delay is constant now, reported to the host (41 samples at 44.1 and 48, 80 at 96 and 159 at 192 kHz),
  and the same when switched off.
- With `TSM1N3_HEADLESS` there is no editor: `module.wasm` plays, `ui.wasm` holds a second processor that is only edited and shown.

xsimd's SSE code runs on WebAssembly's 128 bit SIMD through Emscripten's headers.
