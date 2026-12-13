#!/bin/sh
# Build pico-duke3D for the Adafruit Fruit Jam with the Fruit Jam Touch Deck
# 2.8" (HW_CONFIG 19): the picture on the Deck's SPI LCD instead of HDMI.
#
# Differences from ./fruitjam-build.sh, all of which have to move together:
#   * -DDUKE_BOARD=fruitjamtd force-includes fruitjamtd_cflags.h.
#   * -DDUKE_LCD=ON builds src/pico/duke_lcd.c and the ili9341 driver
#     instead of pico_hdmi.
#   * -DDUKE_USB_CDC_STDIO=ON puts the console on USB CDC (USB-C port).
#
# Artifact: build_fruitjamtd/src/pico/duke3d_game.uf2
set -e
TAG=fruitjamtd
BUILD=build_${TAG}

if [ -z "${PICO_SDK_PATH}" ]; then
    echo "PICO_SDK_PATH is not set" >&2
    exit 1
fi

# NOTE: the -include of ${TAG}_cflags.h and the board/platform/build-type
# defaults now live in CMakeLists.txt, so a plain `cmake -S . -B build`
# (e.g. VSCode / CMake Tools) configures identically. The -D flags below are
# kept for explicitness but are redundant with those defaults.
cmake -S . -B "$BUILD" \
    -G Ninja \
    -DCMAKE_BUILD_TYPE=MinSizeRel \
    -DPICO_SDK_PATH="${PICO_SDK_PATH}" \
    -DPICO_PLATFORM=rp2350-arm-s \
    -DPICO_BOARD=adafruit_fruit_jam \
    -DDUKE_BOARD=${TAG} \
    -DDUKE_LCD=ON \
    -DDUKE_USB_CDC_STDIO=ON \
    ${CMAKE_ARGS} "$@"

cmake --build "$BUILD" -j"$(nproc)"

echo
echo "Artifact: $BUILD/src/pico/duke3d_game.uf2"
