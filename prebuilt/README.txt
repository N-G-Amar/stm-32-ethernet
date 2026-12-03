Prebuilt from this exact tree (make OPT="-O2 -g", arm-none-eabi-gcc 13.2.1).
Flash both: CM7 -> 0x08000000, CM4 -> 0x08100000 (addresses are inside the .hex/.elf).
Static IP 192.168.1.10, TCP port 5000. Rebuild if you change net_config.h.
