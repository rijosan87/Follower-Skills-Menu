# Licensing

This plugin is licensed **GPL-3.0-or-later**. The full text is in `COPYING` at the project root.

## Why GPL

The plugin statically links [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG) 7.5.1, which is GPL-3.0-or-later. Distributing the built DLL means distributing a GPL combined work, so the matching source must be available.

CommonLibSSE-NG also grants a modding exception and a linking exception. See its [EXCEPTIONS.md](https://github.com/alandtse/CommonLibSSE-NG/blob/v7.5.1/EXCEPTIONS.md).

## Third-party components

These are the libraries used by the build, directly or through CommonLibSSE-NG.

| Component | License |
|---|---|
| CommonLibSSE-NG 7.5.1 | GPL-3.0-or-later |
| spdlog | MIT |
| fmt | MIT |
| DirectXMath | MIT |
| DirectXTK | MIT |
| nlohmann/json | MIT |
| SimpleIni | MIT |
| toml11 | MIT |
| rapidcsv | BSD-3-Clause |
| Xbyak | BSD-3-Clause |
| SKSE Menu Framework header | LGPL-2.1 |
