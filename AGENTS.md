# Xiaomi Pen companion

Read [README](README.md), [usage](docs/usage.md), [maintenance](docs/maintenance.md)
and [UniXNU repository layout](https://unixnu.com/contributing/repository).
Keep this app standalone. Preserve saved motion settings, the bundle identifier,
the local signing workflow and the boundary between kernel and userspace input.
Keep the English guide and Chinese quick start aligned with the UI.
Run `python3 scripts/check-host.py` from this directory. Report hardware observations
separately. Publish source only. Never commit a keychain, signing identity,
private diagnostic log, system image or packaged application.
