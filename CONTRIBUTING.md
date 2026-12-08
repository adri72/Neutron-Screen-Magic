# Contributing to Neutron Screen Magic

Found a bug? [Open an issue](https://github.com/adri72/Neutron-Screen-Magic/issues) with the app version, Windows version and steps to reproduce it. For a new feature or a larger change, [start a discussion](https://github.com/adri72/Neutron-Screen-Magic/discussions) so we can talk it through first.

## Sending a change

1. Fork the repository and create a branch from `main` in your fork.
2. Keep the change focused. Follow the [build instructions](README.md#build-from-source) and test what you changed.
3. Push to your fork and open a pull request against `adri72/Neutron-Screen-Magic:main`.
4. Explain what changed and how you tested it. For display changes, include a screenshot if you can. Mention whether you tested on a physical display.

GitHub Actions checks the renderers, builds the Windows app and telemetry helper, and tests regional formats, time zones and startup. A maintainer may need to approve the first run.

Leave `VERSION` and release packages to the maintainer. Please keep personal settings, logs and build outputs out of your commits.

Contributions are covered by the [MIT License](LICENSE). Identify any third-party code you add and include its license.
