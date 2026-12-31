# Kanti Voice for Touch Portal

Press a button on your phone, and your computer says a sentence. For your stream, your studio or your home.

![A Touch Portal button with the action Say](preview.png)

**[Hear it](https://kantiai.com/?utm_source=touch-portal&utm_medium=listing)**: type a sentence and listen in your browser.

## Quick start

1. Download `KantiVoice-1.0.1.tpp` from the [latest release](https://github.com/kantiai/kanti-voice-touch-portal/releases/latest).
2. In Touch Portal on the computer, press the wrench, choose **Import plug-in** and pick the file. Trust the plug-in when Touch Portal asks.
3. Edit a button and add the action **Kanti Voice, Say a sentence**. Write your sentence and press the button.

## What it does

- **Say a sentence**: you can put Touch Portal's own values in the text, such as a counter or the time. A new sentence ends the one before.
- **Stop speaking**: quiet at once.

The voice speaks English. It is in the plug-in and runs on your computer, so there is no account, no key and no network request. Put your stream program's desktop sound on, and your viewers hear it too.

## What it needs

Touch Portal 4 or newer with its Pro Upgrade, which plug-ins need, on Windows, a Mac (Intel or Apple) or 64-bit Linux. On Linux it plays with `paplay` or `aplay`.

## How it is tested

Each change builds the plug-in once and runs that file on Windows, a Mac and Linux. A script plays Touch Portal's part and sends the messages from its documentation, while the sound card is recorded. The real Touch Portal for Linux loads it, starts it and lists both actions. Pressing the button on a phone is the one step that no machine does for us.

## Build it

`sh build.sh` with zig 0.14, python3 and zip makes the file for all systems.

## Related

[Stream Deck, OBS, Companion and more](https://github.com/kantiai/kanti-sdk) use the same voice.

Apache License 2.0. The pronunciations use the CMU Pronouncing Dictionary, see `CMUDICT-LICENSE`.
