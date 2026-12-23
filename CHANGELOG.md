# Changelog

All notable changes to Vocal Comp are listed here. Downloads are on [GitHub Releases](https://github.com/dripstaltd/VocalCompTool/releases).

## [Unreleased]

### Added
- Up and Down move the last swiped or clicked part to the previous or next take. Only that part changes, and neighbouring parts keep their takes. With no selected part, the block under the playhead moves.
- The selected part is outlined in the comp lane. Clicking or right-clicking a comp block selects it.

### Fixed
- The standalone app can open a saved Mixcraft 9 project with Open MX9 or by dropping the .mx9 file. Before, this only worked in the VST3.

## [1.1.1] - 2026-12-22

### Added
- Windows x64 MSI installer, alongside the ZIP, with a readme and SHA-256 checksums.
- A Windows default output option appears if the host suspends preview processing.
- Guide and Learn cover the transport, timing, looping and saving workflow.

### Changed
- Stop Mixcraft and click inside the editor to preview. Space starts and stops preview. Click the ruler, a take, the backing or the comp to seek while listening.
- Drag the ruler in either direction to loop a section. The loop stays put while you swipe takes. L toggles it, Clear Loop removes the range and Esc clears both loop and solo.
- Right-click a comp block to loop that region. Left and Right move between edits, F fits and S toggles snap.

### Fixed
- Preview seeking, looping and keyboard controls.

## [1.1.0] - 2026-12-22

### Added
- Mixcraft 9 lane import. Open MX9 reads a saved project, and you choose the vocal and backing tracks. All occupied take lanes load together.
- Backing preview synced to the saved timeline.
- Comp editor that plays the comp directly on the vocal track and keeps the original recordings intact. Save to DAW keeps the comp in the Mixcraft project.
- Windows x64 VST3 ZIP release.

[Unreleased]: https://github.com/dripstaltd/VocalCompTool/compare/v1.1.1...HEAD
[1.1.1]: https://github.com/dripstaltd/VocalCompTool/compare/v1.1.0...v1.1.1
[1.1.0]: https://github.com/dripstaltd/VocalCompTool/releases/tag/v1.1.0
