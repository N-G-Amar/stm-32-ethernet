# stm-32-ethernet: AMR Processor PC ⇄ STM32H747I-DISCO over Ethernet/TCP

A complete dual-core STM32CubeIDE project. You clone it, import it, build, flash, and it runs.

| | |
|---|---|
| **Board** | STM32H747I-DISCO (STM32H747XIH6, Cortex-M7 + Cortex-M4) |
| **PHY** | LAN8742A over RMII. Auto-negotiation and auto-MDIX, so a direct cable to the PC works |
| **Stack** | lwIP 2.1.3, bare-metal (`NO_SYS=1`), raw TCP API (bundled, nothing to install) |
| **Roles** | **STM32 = TCP server** at `192.168.1.10:5000`. **PC = client** (`PC/amr_client.py`) |
| **Cores** | CM7 runs clocks, MPU/cache and all networking. CM4 is woken after init and is free for motor control |

> **Status:** both cores build with zero warnings, both with the Makefile and with the exact file and flag set of the CubeIDE projects (Debug and Release). The protocol layer has passed end-to-end tests against the PC client. **It has not been run on a physical board yet.** The first power-up checklist is in section 5.

---

## 1. ⚠️ Board hardware modification (required for Ethernet)

As shipped, the DISCO board routes **PC1** to the digital MEMS microphone. The Ethernet PHY needs PC1 as **ETH_MDC**. Without the MDC clock, the MCU cannot talk to the PHY over MDIO, so the link never comes up.

| Goal | Solder bridges (see UM2411, Ethernet section) |
|---|---|
| **Minimum, Ethernet only** (the microphone stops working) | **SB8 → closed (ON)**, **SB21 → open (OFF)** |
| ST's full rework (Ethernet *and* the microphone, rerouted) | open **SB21, SB45, R87** · close **SB22, SB44, SB17, SB8** |

If this rework is missing, the UART log prints `LAN8742 PHY not answering on MDIO`, and LD3 (link) never turns on.

## 2. Quick start

```text
1. git clone https://github.com/N-G-Amar/stm-32-ethernet
2. STM32CubeIDE → File → Import → General → Existing Projects into Workspace
      Root directory: the cloned folder
      ✔ Search for nested projects
      → imports AMR_Ethernet, AMR_Ethernet_CM7, AMR_Ethernet_CM4
      (leave "Copy projects into workspace" UNCHECKED: the projects use relative links)
3. Build AMR_Ethernet_CM7 and AMR_Ethernet_CM4 (hammer icon, Debug or Release)
4. Flash both cores (see section 3)
5. Plug a cable from the DISCO RJ45 into the PC
6. Set the PC NIC to 192.168.1.100 / 255.255.255.0
7. ping 192.168.1.10
8. python PC/amr_client.py --ip 192.168.1.10 status
```

The command-line build gives the same result:

```bash
make            # build/CM7/AMR_Ethernet_CM7.{elf,hex,bin}  build/CM4/AMR_Ethernet_CM4.{elf,hex,bin}
make flash      # needs STM32_Programmer_CLI on PATH
```

You need `arm-none-eabi-gcc` on your PATH. On Linux, install `gcc-arm-none-eabi libnewlib-arm-none-eabi`. CubeIDE also ships its own copy. CI runs the same build on every push (`.github/workflows/build.yml`).

## 3. Flashing a dual-core board

The CM7 image goes to flash bank 1 (`0x08000000`) and the CM4 image to bank 2 (`0x08100000`). You need to program both. Pick one of these:

* **STM32CubeProgrammer (simplest):** connect over ST-LINK, open `AMR_Ethernet_CM7.elf` and click *Download*. Then open `AMR_Ethernet_CM4.elf` and click *Download*. Then reset the board.
* **CubeIDE debug session:** in the debug configuration for `AMR_Ethernet_CM7`, go to the *Startup* tab and click *Add…*. Select the project `AMR_Ethernet_CM4` with *Download* ticked and *Load symbols* unticked. After that, one debug launch programs both cores.
* **CLI:** run `make flash`.

The default DISCO option bytes boot both cores. The CM7 never waits for the CM4, so networking still comes up even if the CM4 image is missing.

## 4. What runs where

```
CM4 boots ─► arms HSEM0 notification ─► STOP  ············► wakes ─► HAL_Init ─► blinks LD2
CM7 boots ─► MPU (+ETH regions) ─► I/D-cache ─► HAL ─► 400 MHz ─► GPIO ─► release HSEM0 ─┘
          ─► USART1 log ─► MX_ETH_Init (RMII, MAC from UID) ─► lwIP + LAN8742 ─► TCP :5000
          ─► loop: net_app_process()  (RX, lwIP timers, link poll, heartbeat, telemetry)
```

| LED | Meaning |
|---|---|
| LD1 | CM7 heartbeat (1 Hz). Blinks fast if `Error_Handler()` was hit |
| LD2 | CM4 heartbeat (2 Hz) |
| LD3 | Ethernet link up (PHY reports 10/100) |
| LD4 | A PC client is connected |

**UART log:** ST-LINK virtual COM port (USART1 on PA9/PA10), **115200 8N1**.

**Clock:** HSE 25 MHz → PLL1 → 400 MHz SYSCLK, 200 MHz AXI/AHB, 100 MHz APB. This uses VOS1 and a direct SMPS supply (`USE_PWR_DIRECT_SMPS_SUPPLY`, the same setting as ST's DISCO examples).

**Ethernet pins** (AF11, very high speed):

| Signal | Pin | Signal | Pin | Signal | Pin |
|---|---|---|---|---|---|
| REF_CLK | PA1 | MDIO | PA2 | CRS_DV | PA7 |
| MDC | PC1 (needs SB8/SB21, section 1) | RXD0 | PC4 | RXD1 | PC5 |
| TX_EN | PG11 | TXD1 | PG12 | TXD0 | PG13 |

### Memory map (the H7-specific part, already wired into the linker scripts and the MPU)

| Region | Use | MPU |
|---|---|---|
| DTCM `0x20000000` 128K | CM7 `.data`/`.bss`/heap/stack | default |
| D2 SRAM1 `0x30000000` (= CM4 `0x10000000`) 128K | **CM4 RAM** (CM4 linker limited to 128K) | — |
| D2 SRAM2 `0x30020000` 128K | lwIP heap (`LWIP_RAM_HEAP_POINTER`) | region 13, non-cacheable |
| D2 SRAM3 `0x30040000` 256 B | ETH DMA descriptors | region 15, device |
| D2 SRAM3 `0x30040100` ~19K | ETH RX zero-copy buffers | region 14, non-cacheable |
| D3 SRAM `0x38000000` 64K | free: use it for the CM7↔CM4 mailbox | — |

Linker `ASSERT`s fail the build if you grow the descriptors or buffers past their regions. TX data sitting in DTCM, which the ETH DMA cannot reach, is copied into the heap automatically.

## 5. First power-up checklist

1. **UART log appears** (`=== AMR Ethernet | ... @ 400 MHz ===`). This confirms the clocks and power are OK.
2. **LD3 turns on after you plug in the cable.** This confirms the PHY and MDIO work. If the log says `PHY not answering`, see section 1.
3. **`ping 192.168.1.10` replies.** This confirms the MAC, DMA, MPU and lwIP all work.
4. **`python PC/amr_client.py status` shows `link_str 100M-FD`, and LD4 turns on.** This confirms TCP works.
5. **`python PC/amr_client.py ping -n 500`** prints latency statistics. Expect well under 1 ms on a direct cable.

## 6. PC client and protocol

```bash
python PC/amr_client.py --ip 192.168.1.10 ping -n 500
python PC/amr_client.py status
python PC/amr_client.py vel 0.3 0.0 --rate 20 --duration 5    # streaming CMD_VEL = heartbeat
python PC/amr_client.py telemetry --period 50 --duration 3
python PC/amr_client.py estop on
```

Frame layout: `AA 55 | ID | SEQ | LEN u16 LE | PAYLOAD | CRC16-CCITT-FALSE LE`

| ID | Dir | Payload | Reply |
|---|---|---|---|
| 0x01 PING | PC→MCU | ≤256 B | 0x81 PONG (echo) |
| 0x10 CMD_VEL | PC→MCU | float v [m/s], float w [rad/s] | 0x90 ACK / 0xFF NACK (length, e-stop, range, NaN) |
| 0x11 ESTOP | PC→MCU | u8 1=on, 0=off | ACK |
| 0x20 GET_STATUS | PC→MCU | — | 0xA0 STATUS (28 B) |
| 0x21 SET_TELEMETRY | PC→MCU | u16 period_ms (0 = off) | ACK, then 0xB0 TELEMETRY is pushed periodically |

**Safety:** if no valid frame arrives within 500 ms, the firmware forces velocity to 0 and calls `amr_on_comm_timeout()`. A client disconnect also stops motion. TCP keepalive detects a pulled cable within a few seconds.

## 7. Where to put your code

* **Motor commands:** `CM7/Core/Src/main.c` → `amr_on_cmd_vel()`. Either drive the motors directly, or write `{v, w}` to D3 SRAM and notify the CM4 through an HSEM.
* **CM4 control loop:** `CM4/Core/Src/main.c`, inside `USER CODE BEGIN 3`.
* **IP, port, timeouts:** `CM7/Net/Inc/net_config.h`.
* **Keep `net_app_process()` running every few ms.** Never block the CM7 main loop.

## 8. About `AMR_Ethernet.ioc`

The `.ioc` is a **reference** for the pinout and clock tree, so you can view them in CubeMX. **Do not run *Generate Code* into this tree.** `main.c`, `MX_ETH_Init()` and the DMA descriptor placement are maintained by hand, and CubeMX would overwrite them or add conflicting copies. The project does not need the `.ioc` to build. It was written by hand and has not been opened in CubeMX. If CubeMX complains, delete the file; nothing in the build depends on it. To change pins or clocks, generate into a *separate* folder and copy the `MX_*` and `HAL_*_MspInit` changes across.

## 9. Repository layout

```
stm-32-ethernet/
├── .project                  CubeIDE root project (AMR_Ethernet)
├── AMR_Ethernet.ioc          CubeMX reference (pinout/clock)
├── Makefile                  CLI build for both cores
├── Common/Src/system_stm32h7xx.c        dual-core SystemInit (ST)
├── Drivers/CMSIS/…  Drivers/STM32H7xx_HAL_Driver/…   (ST, bundled)
├── Middlewares/Third_Party/LwIP/…       lwIP 2.1.3 (bundled)
├── CM7/  .project .cproject STM32H747XIHX_FLASH.ld
│   ├── Core/{Inc,Src,Startup}           main, MSP (ETH/UART pins), IRQs, startup
│   └── Net/{Inc,Src}                    LAN8742 driver, ethernetif, MPU, TCP server, protocol
├── CM4/  .project .cproject STM32H747XIHX_FLASH.ld (RAM limited to 128K)
│   └── Core/{Inc,Src,Startup}
├── PC/amr_client.py          PC client (CLI + library, stdlib only)
└── test/                     host build of the protocol layer, for testing without a board
```

## 10. Troubleshooting

| Symptom | Fix |
|---|---|
| No UART output, LD1 not blinking | Both images must be flashed and the board reset. Check the ST-LINK VCP COM port at 115200 |
| LD1 blinks fast | `Error_Handler()`: clock or ETH init failed. Debug the CM7 and check the call stack |
| `PHY not answering on MDIO` | Do the SB8/SB21 rework (section 1) |
| LD3 on, but no ping | The PC NIC is not on 192.168.1.x, or a firewall is blocking ICMP. Try another cable or port |
| Ping works, then stops | Something changed the MPU or cache order. `MPU_Config()` must run before `SCB_EnableDCache()` |
| HardFault after editing the CM4 | The CM4 RAM grew past 128K into the CM7 Ethernet memory. Keep the CM4 `RAM` region at 128K |
| TCP connects, but there are no replies | The CM7 main loop is blocked. Keep `net_app_process()` running |

## Licenses

Code in `CM7/Net`, `CM7/Core`, `CM4/Core`, `PC` and `test` belongs to this project. The bundled third-party code keeps its own license: STM32H7 HAL and CMSIS device files (BSD-3-Clause, STMicroelectronics), CMSIS Core (Apache-2.0, Arm), and lwIP (BSD, see `Middlewares/Third_Party/LwIP/COPYING`).
