# store_app — Standalone Catalog / Store Client (`.xex`)

A planned lightweight Xbox 360 application (styled after native Metro UI) launched from a custom dashboard tile via [`plugin/`](../plugin/README.md) and returning cleanly to stock `dash.xex` on exit.

## Why a Standalone `.xex` Instead of Patching `Dash.MP.*`

The built-in Xbox Live Marketplace modules (`Dash.MP.*`) are tightly coupled to `SignedInToLive`, Kerberos/`XAuth` tokens, legacy `catalog.xboxlive.com` payloads, and DRM signatures. A dedicated `.xex` client provides:
- full control over UI, search, and categories;
- direct downloads with progress bar and SHA-256 verification;
- zero dependency on retired Xbox Live protocols;
- compatibility with any user-configured JSON catalog (`catalog.json` / `config.ini`).

## Catalog Format

See [`catalog.example.json`](catalog.example.json). Only open/homebrew sources or a user-maintained index are intended.

## Build

Built locally using your Xbox 360 XDK (`$(XEDK)`).
