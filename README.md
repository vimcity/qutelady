# qutelady

An unofficial keyboard-first browser built on Ladybird 2026.50.1. The Qt frontend adds modal navigation, hints, a command palette, configurable bindings, themes and session recovery. This repository retains upstream history.

![Compact matte tabs](Documentation/Images/qutelady-matte-tabs.png)

![Matte command palette](Documentation/Images/qutelady-matte-palette.png)

Start with the [build and keyboard guide](Documentation/KeyboardBrowsing.md). Run `task test`, `task install` and `task run`. Type `:help` to explore bindings and `:theme matte` for the look above. macOS is the tested platform. Linux uses the same Qt frontend and has experimental installation support.

This build depends on manual updates. Use `task check` to find releases and review and test each upgrade before installing it. Only run userscripts you trust with the current page URL.

### Credits

Built on [Ladybird](https://github.com/LadybirdBrowser/ladybird) with keyboard conventions from [qutebrowser](https://qutebrowser.org/). The initial patch adapted hint IPC, focus ordering, input method handling and bookmark popup routing from Jarrett’s [Ladyboard](https://github.com/kratss/ladyboard/tree/85a06dea19407f1012ff14106343518370854c70). See the [license](LICENSE) and [initial adaptation](https://github.com/vimcity/qutelady/commit/87ac5e30db6).

---

## Upstream README

# Ladybird

[Ladybird](https://ladybird.org) is a truly independent web browser, using a novel engine based on web standards.

> [!IMPORTANT]
> Ladybird is alpha software, so some websites won’t work, and it will crash sometimes.
> When that happens, tell us! You can report a broken site from inside the browser.
> After a crash, you can read the crash report and decide whether to send it.
> Our [privacy policy](https://ladybird.org/privacy/) has the details.

## Features

We aim to build a complete, usable browser for the modern web.

Ladybird uses a [multi-process architecture](Documentation/ProcessArchitecture.md) with a main UI process,
WebContent renderer processes, and helper processes for tasks such as networking, image decoding, compositing and media.

Documents from different sites run in separate renderer processes, each sandboxed from the rest of the system.
Image decoding and network connections are done out of process, separately for each site, to be more robust against
malicious content.

At the moment, many core library support components are inherited from SerenityOS:

- LibWeb: Web rendering engine
- LibJS: JavaScript engine
- LibWasm: WebAssembly implementation
- LibCrypto/LibTLS: Cryptography primitives and Transport Layer Security
- LibHTTP: HTTP/1.1 client
- LibGfx: 2D Graphics Library, Image Decoding and Rendering
- LibUnicode: Unicode and locale support
- LibMedia: Audio and video playback
- LibCore: Event loop, OS abstraction layer
- LibIPC: Inter-process communication

## How do I run this?

Download the alpha release for Linux or macOS from [ladybird.org](https://ladybird.org/download/).

To build it yourself, see the [build instructions](Documentation/BuildInstructionsLadybird.md).

Ladybird runs on Linux, macOS, Windows (with WSL2), and many other \*Nixes.

## How do I read the documentation?

Code-related documentation can be found in the [documentation](Documentation/) folder.

## Get in touch and participate!

Join [our Discord server](https://discord.gg/nvfjVJ4Svh) to participate in issue and development discussions.

Please read [Getting involved with Ladybird](Documentation/GettingStartedContributing.md) if you're new to Ladybird and want to help.

Before opening an issue, please see the [issue policy](CONTRIBUTING.md#issue-policy) and the [detailed issue-reporting guidelines](ISSUES.md).

The project participation guidelines can be found in [`CONTRIBUTING.md`](CONTRIBUTING.md).

## License

Ladybird is licensed under a 2-clause BSD license.
