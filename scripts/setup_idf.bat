@echo off
call "C:\Espressif\frameworks\esp-idf-v5.5.1\export.bat"
echo ESP-IDF environment is ready!
echo Available commands:
echo   idf.py build          - Build the project
echo   idf.py -p COM3 flash  - Flash to device
echo   idf.py -p COM3 monitor - Monitor serial output
echo   idf.py -p COM3 flash monitor - Flash and monitor
cmd /k