One-time setup (already done):
arduino-cli config add board_manager.additional_urls https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json
arduino-cli core update-index
arduino-cli core install rp2040:rp2040
arduino-cli lib install "PicoDVI - Adafruit Fork"

Compile + upload any sketch:
# Compile
arduino-cli compile --fqbn rp2040:rp2040:adafruit_feather_dvi ./04_snoise

# Upload (board must be in BOOTSEL mode: hold BOOT, tap RESET, release BOOT)
arduino-cli upload -p /dev/cu.usbmodem14101 --fqbn rp2040:rp2040:adafruit_feather_dvi ./04_snoise

The FQBN rp2040:rp2040:adafruit_feather_dvi and port /dev/cu.usbmodem14101 are the same for all your sketches in this repo.


