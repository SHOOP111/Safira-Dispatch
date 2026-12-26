# The sounds of Safira

Press **V** to mute or restore all sound, including menu cues. The setting lasts until you quit. To skip opening an audio device entirely, launch `SafiraDispatch --silent`. Restart without the flag to enable sound. The game also continues silently if it cannot open an output device.

## Controls and cues

| Action | Sound |
| --- | --- |
| Press **F** or the top face button near a parked car | The latch releases, the hinge moves and the starter turns over. |
| Press **F** or the top face button to leave a stopped car | The door swings shut with a low thump and a latch click. |
| Hold **H** or press in the left stick while driving | Each car has its own horn. |
| Approach a new City trail landmark | A journal stamp and a short metallic ring mark the discovery. |
| Press **P** for photo mode, then **Enter** or the bottom face button | A double shutter click confirms that the photograph was saved. A buzz signals a write failure. |

Pausing, opening a menu or entering a conversation fades the street sounds. You can still hear the interface, including separate cues for messages, payments and repairs.

## On the street

Walk south to the waterfront and the surf grows louder. Gulls call during daylight, birds gather in parks, and crickets take over at night. In the Foundry, a low machine hum carries across the streets. Shoes and tires keep splashing after the last raindrops fall.

Layla's heel strikes follow the same stride that animates her feet. Each strike combines a short thump with a quieter scrape. Road surfaces change the pitch, and speed changes the force.

Each of the six cars has its own idle and engine range. Throttle, reverse, damage and gear changes affect the sound as you drive. Nearby traffic pans east and west with the map. Its pitch rises on approach and drops as it passes. Two short echoes suggest sound reflecting off nearby walls.

## Mixer and CI checks

The mixer generates stereo sound at 48 kHz from oscillators, filtered noise and short envelopes. It uses no recordings, music or external audio assets. The game sends snapshots and events through a fixed queue. The raylib callback mixes up to four nearby vehicles and 28 brief effects alongside the player's car and the environment. A soft limiter controls peaks when sounds overlap.

GitHub Actions runs `tests/audio.cpp` offline to check the mixer on Linux and Windows. The Linux desktop job also runs `tests/device.cpp` with ALSA's null device as the default output. It observes raylib's stereo buffers before ALSA discards them, checking that the stream carries sound during play, falls silent when muted and resumes after unmuting. It also checks paused menu feedback, shutdown and reopening the device. This smoke test needs no speakers.
