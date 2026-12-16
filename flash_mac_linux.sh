#!/bin/sh
# Loads the HF150 companion firmware onto a XIAO ESP32-S3 over USB.
# BATTERY UNPLUGGED: the XIAO's USB also feeds the flight controller.
#   ./flash_mac_linux.sh            finds the XIAO by itself if it is the only board on USB
#   ./flash_mac_linux.sh /dev/...   or name its port
cd "$(dirname "$0")" || exit 1
if ! python3 -m esptool version >/dev/null 2>&1; then
  echo "The flashing tool is not installed yet. Run this once, then start again:"
  echo "  python3 -m pip install \"esptool<5\""
  exit 1
fi
PORT="$1"
if [ -z "$PORT" ]; then
  FOUND=$(ls /dev/cu.usbmodem* /dev/ttyACM* 2>/dev/null)
  COUNT=$(printf '%s\n' "$FOUND" | grep -c .)
  if [ "$COUNT" -eq 0 ]; then
    echo "No board found on USB. Plug the cable into the XIAO (the small board on top)."
    echo "If it is still not seen, hold its B button while you plug it in."
    exit 1
  fi
  if [ "$COUNT" -gt 1 ]; then
    echo "More than one board is on USB:"
    printf '%s\n' "$FOUND"
    echo "Unplug the others, or name the XIAO's port: ./flash_mac_linux.sh /dev/..."
    exit 1
  fi
  PORT="$FOUND"
fi
echo "Is the battery unplugged? Loading onto $PORT ..."
python3 -m esptool --chip esp32s3 --port "$PORT" --baud 460800 --before default_reset --after hard_reset \
  write_flash -z --flash_mode dio --flash_freq 80m --flash_size 8MB \
  0x0000 bootloader.bin 0x8000 partitions.bin 0xe000 boot_app0.bin 0x10000 firmware.bin
