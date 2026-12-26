# The sounds of Safira

Walk south to the waterfront and the surf grows louder. Gulls call during daylight, birds gather in parks, and crickets take over at night. In the Foundry, a low machine hum carries across the streets. During a shower, individual drops and steady rain fade as the sky clears. Shoes and tires keep splashing until the road dries.

## Movement and feedback

Layla's heel strikes follow the same stride that animates her feet. Each strike combines a short thump with a quieter scrape. Road surfaces change the pitch, and speed changes the force.

Each of the six cars has its own idle, engine range, harmonic balance and horn. Throttle, reverse, damage and gear changes affect the sound as you drive. Nearby traffic pans east and west with the map. Its pitch rises on approach and drops as it passes. Two short echoes suggest sound reflecting off nearby walls.

Menu taps, messages, fares and repairs have separate cues. Pausing fades the street sounds while leaving the interface audible.

## Implementation

The mixer generates stereo sound at 48 kHz from oscillators, filtered noise and short envelopes. It uses no recordings, music or external audio assets. The game sends snapshots and events through a fixed queue. The raylib callback mixes up to four nearby vehicles and 28 brief effects alongside the player's car and the environment. A soft limiter controls peaks when sounds overlap.

`Audio::init(false)` skips device creation. If opening an output fails, the game can continue silently. The CI checks in `tests/audio.cpp` exercise the same mixer offline, without a sound card.
