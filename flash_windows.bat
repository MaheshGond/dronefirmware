@echo off
rem Loads the HF150 companion firmware onto a XIAO ESP32-S3 over USB.
rem BATTERY UNPLUGGED: the XIAO's USB also feeds the flight controller.
cd /d "%~dp0"
python -m esptool version >nul 2>&1
if errorlevel 1 (
  echo The flashing tool is not installed yet. Run this once, then start again:
  echo   python -m pip install "esptool<5"
  exit /b 1
)
if "%1"=="" (
  echo Name the XIAO's port, for example:  flash_windows.bat COM5
  echo Device Manager, under Ports, shows it when the XIAO is plugged in.
  exit /b 1
)
echo Is the battery unplugged? Loading onto %1 ...
python -m esptool --chip esp32s3 --port %1 --baud 460800 --before default_reset --after hard_reset write_flash -z --flash_mode dio --flash_freq 80m --flash_size 8MB 0x0000 bootloader.bin 0x8000 partitions.bin 0xe000 boot_app0.bin 0x10000 firmware.bin
