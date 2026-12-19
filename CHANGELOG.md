# Changelog

Add a section per release, headed with the tag. `release-notes.sh` extracts the
section matching the tag being released and puts it in the GitHub release body,
so keep the heading text exactly the tag name.

## v0.8

### Added

- **Adafruit Fruit Jam with the [Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562)**
  is now supported (`duke3d_game_fruitjamtd.uf2`). The game is shown on the display of
  the Touch Deck instead of over HDMI, and sound plays on the Fruit Jam's speaker or
  headphones. USB devices and the Wii Classic pad work as on the Fruit Jam. See
  [Which board](https://github.com/PicoPlus-devel/pico-duke3D#which-board).

## v0.7.1

### Fixed

- **The PSRAM of a Pimoroni Pico Plus 2 is now found** on boards that expect a PSRAM
  chip on GPIO 8, such as the Olimex RP2040-PICO-PC with a Pico Plus 2 in place of the
  Pico 2. When no PSRAM answers on GPIO 8, the game also tries GPIO 47, where the Pico
  Plus 2 has it.

## previous changes

See [HISTORY.md](https://github.com/PicoPlus-devel/pico-duke3D/blob/main/HISTORY.md)
