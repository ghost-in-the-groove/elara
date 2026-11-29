# 0199. A MIDI pedal plays, pauses and turns pages

- Status: Accepted
- Date: 2026-11-29

## Context

A player with a guitar in their hands has no hand free for the keyboard.
Players ask Guitar Pro for control by a MIDI pedal, by name: play and pause,
and turn the page. Foot controllers and page turners send MIDI over USB or
Bluetooth: most a controller change (the sustain pedal's 64, or one of their
own), some a note or a program change; a pedal held down may repeat its value,
and an expression pedal sends every value on its way down.

Other page turners type keys instead, mostly Page Down and Page Up; those
need no MIDI, only keys that turn the score's pages.

## Decision

- `audio::PedalMap` maps each action (play or pause, next page, previous
  page) to one `PedalTrigger`: a controller on a channel (pressed as it goes
  to 64 or above, again only after it has gone below), a note starting, or a
  program change. A trigger asks for one action at a time. The map is learned
  from the pedal, not guessed: `pressOf()` says what a message presses, so
  pressing the pedal once binds it.
- `audio::MidiInputPort` (elara_audio_juce, JUCE behind a pimpl as for the
  microphone, ADR-0002) listens to one MIDI input; its callback, on the
  system's MIDI thread, queues short channel messages in a lock-free ring that
  the interface thread reads. System messages (clock, sysex) are left out.
- `elara-cli midi-inputs` lists the inputs; `elara-cli pedal --map
  ACTION=TRIGGER ... --messages ...` reports what each message presses and
  asks for, and `--listen SECONDS [--input ID]` does it for an input's
  messages, so a pedal can be tried without the window.

## Consequences

- The tests drive the map with messages; no test needs a MIDI device, and CI
  has none. Listening is checked only for an input that is not there.
- The window's part (choosing the input, learning each action, remembering
  them, and Page Down and Page Up turning pages for the pedals that type
  keys) is the next step.
- Only channel messages are read, three bytes at most: a pedal that sends
  sysex or MIDI 2.0 messages is not understood.
