# AMR Ethernet link: STM32H747I-DISCO (CM7) ⇄ PC over TCP

* **Board:** STM32H747I-DISCO. Ethernet runs on the **Cortex-M7**. The CM4 is free for motor control.
* **PHY:** LAN8742A, RMII interface, auto-negotiation and auto-MDIX (a direct cable to the PC works).
* **Stack:** lwIP 2.1.x with `NO_SYS=1` (bare metal, no RTOS), using the raw TCP API.
* **Roles:** the STM32 is the **TCP server** on `192.168.1.10:5000`. The PC is the **client**.

## Project layout

```text
CM7/Net/Inc/       Ethernet, lwIP, PHY and protocol headers
CM7/Net/Src/       Ethernet, PHY, TCP server and AMR protocol implementation
CM7/linker/        DMA and lwIP memory placement
CM7/main_integration.c
PC/amr_client.py  Python TCP client
test/             Host-side protocol test and stubs
```

## CubeMX / CubeIDE setup

1. Use STM32Cube_FW_H7 v1.10.0 or newer. This code targets the newer ETH HAL API (`HAL_ETH_ReadData`, `HAL_ETH_RxAllocateCallback`, etc.).
2. Configure ETH in the **Cortex-M7** context using **RMII**. Set a MAC address such as `00:80:E1:00:00:10`. Use the board's RMII pin preset and verify it against schematic UM2411.
3. Leave CubeMX **Middleware → LwIP disabled**. This project supplies its own `ethernetif.c` and `lwipopts.h`.
4. Enable the M7 I-Cache and D-Cache. Keep CubeMX's MPU settings if required; this implementation configures MPU regions 13–15.
5. Generate the project. The generated `main.c` should contain `heth`, `MX_ETH_Init()`, and the descriptor tables.

## Add lwIP 2.1.x

Use `lwip-tcpip/lwip` at tag `STABLE-2_1_3_RELEASE`, or the LwIP middleware from STM32CubeH7.

Compile:

```
lwip/src/core/*.c
lwip/src/core/ipv4/*.c
lwip/src/netif/ethernet.c
```

Do not compile `src/api/*` or `src/apps/*` for this `NO_SYS=1` configuration.

Put `CM7/Net/Inc` before `lwip/src/include` in the include path. Add all `CM7/Net/Src/*.c` files to the CM7 build.

## Linker and memory configuration

In the CM7 linker script (`STM32H747XIHX_FLASH.ld`), include `CM7/linker/eth_sections.ld` inside `SECTIONS { }`, after `.bss`.

| Address | Contents | MPU |
|---|---|---|
| `0x30020000` (128 KB) | lwIP heap | Region 13, normal non-cacheable |
| `0x30040000` (256 B) | RX/TX DMA descriptors | Region 15, device |
| `0x30040100` (~19 KB) | RX zero-copy buffer pool | Region 14, non-cacheable |

**CM4:** The default CM4 linker layout may claim all 288 KB of D2 SRAM, which overlaps the CM7 Ethernet buffers. Restrict its `RAM_D2` region to SRAM1:

```ld
RAM_D2 (xrw) : ORIGIN = 0x10000000, LENGTH = 128K
```

## CM7 main integration

Add the calls at the indicated points in the generated `main.c`:

```c
/* USER CODE BEGIN 1 */        eth_mpu_config();         // before caches are enabled
/* USER CODE BEGIN SysInit */  eth_d2sram_clk_enable();  // after dual-core boot sync, before MX_ETH_Init
/* USER CODE BEGIN 2 */        net_app_init();           // after MX_ETH_Init
/* while(1) USER CODE 3 */     net_app_process();        // every loop; do not block for long
```

Implement the application hooks shown in `CM7/main_integration.c`:

```c
void amr_on_cmd_vel(float v_mps, float w_radps);
void amr_on_comm_timeout(void);
void amr_on_estop(uint8_t engaged);
void amr_on_client(uint8_t connected);
```

The D2 SRAM clock enable belongs after the dual-core boot synchronization. Enabling D2 too early can cause CubeMX's `D2CKRDY` wait to time out.

## PC client

Set the PC Ethernet adapter to static IP **192.168.1.100**, subnet mask **255.255.255.0**. A gateway is not needed for a direct cable.

The STM32 server is configured as **192.168.1.10:5000**. First check basic connectivity:

```bash
ping 192.168.1.10
```

Run the client from the repository root:

```bash
python PC/amr_client.py --ip 192.168.1.10 ping -n 500
python PC/amr_client.py --ip 192.168.1.10 status
python PC/amr_client.py --ip 192.168.1.10 vel 0.3 0.0 --rate 20 --duration 5
python PC/amr_client.py --ip 192.168.1.10 telemetry --period 50 --duration 3
python PC/amr_client.py --ip 192.168.1.10 estop on
```

The client can also be used as a library, for example from a ROS 2 node:

```python
from amr_client import AmrClient

with AmrClient("192.168.1.10") as amr:
    amr.on_telemetry = lambda state: print(state)
    amr.set_telemetry(50)
    amr.cmd_vel(0.2, 0.1)
```

## TCP protocol

Frame layout:

```text
AA 55 | ID | SEQ | LEN (u16 LE) | PAYLOAD | CRC16-CCITT-FALSE (LE)
```

The CRC is computed over `ID..PAYLOAD`. All fields are little-endian; floating-point values are float32.

| ID | Message | Direction | Payload / reply |
|---|---|---|---|
| `0x01` / `0x81` | PING / PONG | PC → MCU → PC | PING accepts up to 256 bytes; PONG echoes the payload |
| `0x10` / `0x90` | CMD_VEL / ACK | PC → MCU → PC | Two float32 values: linear velocity (m/s), angular velocity (rad/s); may return NACK `0xFF` |
| `0x11` | ESTOP | PC → MCU | One byte: 1 engages, 0 releases |
| `0x20` / `0xA0` | GET_STATUS / STATUS | PC → MCU → PC | STATUS payload is a 28-byte `amr_status_t` |
| `0x21` / `0xB0` | SET_TELEMETRY / TELEMETRY | PC → MCU → PC | `u16 period_ms`; 0 disables, minimum is 10 ms |

### Safety behaviour

- If no valid frame arrives for 500 ms (`AMR_CMD_TIMEOUT_MS`), velocity is forced to zero and `amr_on_comm_timeout()` is called.
- Any valid frame refreshes the heartbeat. Streaming CMD_VEL at 20 Hz or faster is sufficient.
- A client disconnect stops motion.
- TCP keepalive is configured to detect a disconnected cable or unresponsive PC.
- MCU-side limits (`AMR_MAX_LIN_VEL`, `AMR_MAX_ANG_VEL`) are enforced.

## Troubleshooting

| Symptom | Likely cause / check |
|---|---|
| RJ45 link LEDs are off | Check cable, board Ethernet jumpers/solder bridges, and PHY 50 MHz clock |
| `status` reports `phy-error` | Check MDIO pins PA2/PC1 and ensure `MX_ETH_Init()` runs before `net_app_init()` |
| Link is up but ping fails | Check PC address, RMII pin alternate functions/speed, and linker placement of descriptors (expected `DMARxDscrTab @ 0x30040000`) |
| Ping works briefly, then fails or frames corrupt | Ensure `eth_mpu_config()` runs before `SCB_EnableDCache()` |
| HardFault in `HAL_ETH_Init` | Ensure D2 SRAM clock is enabled before `MX_ETH_Init()` |
| `Error_Handler()` at boot | Move `eth_d2sram_clk_enable()` after dual-core boot synchronization |
| Failure starts when CM4 firmware runs | Restrict CM4 `RAM_D2` to 128 KB as described above |
| TCP connects but no replies | Keep `net_app_process()` running every few milliseconds; avoid blocking the main loop |
| `rx_alloc_fail` counter increases | Check for held RX pbufs; consider increasing `ETH_RX_BUFFER_CNT` within linker memory limits |
| Linker ASSERT fails | Reduce descriptor or RX-buffer counts to fit the reserved memory block |

## Forwarding commands to CM4

In `amr_on_cmd_vel()`, write `{v, w, seq}` to a shared structure in D3 SRAM at `0x38000000`. Make it non-cacheable or clean the D-cache as appropriate, then signal CM4 using HSEM (`HAL_HSEM_FastTake()` / `HAL_HSEM_Release()`). Keep heartbeat handling on CM7; the CM4 should receive a zero-velocity command on timeout.

## Verification status

The project notes report that the firmware C files compile for Cortex-M7 against the current STM32H7 HAL and lwIP 2.1.3, and that the protocol layer passed host-side tests for ping, CMD_VEL, e-stop NACK, out-of-range NACK, telemetry, split TCP frames, parser resynchronization, bad CRC handling, and heartbeat timeout.

**The code has not yet been tested on the actual STM32H747I-DISCO board.** The first hardware checks are ping and then `amr_client.py status`.
