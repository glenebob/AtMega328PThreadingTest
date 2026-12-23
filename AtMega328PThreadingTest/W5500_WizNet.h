#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// ============================================================================
// Control Byte Builders (BSB[4:0] | RWB | OM[1:0]) - Variable Data Mode (00)
// ============================================================================
#define W5500_CTRL_COMMON_READ          0x00
#define W5500_CTRL_COMMON_WRITE         0x04

#define W5500_CTRL_SOCK_REG_READ(n)     ((uint8_t)(((4U * (n) + 1U) << 3) | 0x00))
#define W5500_CTRL_SOCK_REG_WRITE(n)    ((uint8_t)(((4U * (n) + 1U) << 3) | 0x04))

#define W5500_CTRL_SOCK_TX_READ(n)      ((uint8_t)(((4U * (n) + 2U) << 3) | 0x00))
#define W5500_CTRL_SOCK_TX_WRITE(n)     ((uint8_t)(((4U * (n) + 2U) << 3) | 0x04))

#define W5500_CTRL_SOCK_RX_READ(n)      ((uint8_t)(((4U * (n) + 3U) << 3) | 0x00))
#define W5500_CTRL_SOCK_RX_WRITE(n)     ((uint8_t)(((4U * (n) + 3U) << 3) | 0x04))

// ============================================================================
// Common Register Offsets (BSB = 00000)
// ============================================================================
#define W5500_REG_MR                    0x0000  // Mode Register (1 byte)
#define W5500_REG_GAR                   0x0001  // Gateway IP Address (4 bytes)
#define W5500_REG_SUBR                  0x0005  // Subnet Mask Address (4 bytes)
#define W5500_REG_SHAR                  0x0009  // Source Hardware (MAC) Address (6 bytes)
#define W5500_REG_SIPR                  0x000F  // Source IP Address (4 bytes)
#define W5500_REG_INTLEVEL              0x0013  // Interrupt Low Level Timer (2 bytes)
#define W5500_REG_IR                    0x0015  // Interrupt Register (1 byte, W1C)
#define W5500_REG_IMR                   0x0016  // Interrupt Mask Register (1 byte)
#define W5500_REG_SIR                   0x0017  // Socket Interrupt Register (1 byte, RO)
#define W5500_REG_SIMR                  0x0018  // Socket Interrupt Mask Register (1 byte)
#define W5500_REG_RTR                   0x0019  // Retry Time-value Register (2 bytes)
#define W5500_REG_RCR                   0x001B  // Retry Count Register (1 byte)
#define W5500_REG_UIPR                  0x0028  // Unreachable IP Address (4 bytes, RO)
#define W5500_REG_UPORTR                0x002C  // Unreachable Port Register (2 bytes, RO)
#define W5500_REG_PHYCFGR               0x002E  // PHY Configuration Register (1 byte)
#define W5500_REG_VERSIONR              0x0039  // Chip Version Register (1 byte, always 0x0004)

// MR Bits
#define W5500_MR_RST                    (1 << 7)
#define W5500_MR_WOL                    (1 << 5)
#define W5500_MR_PB                     (1 << 4)
#define W5500_MR_PPPOE                  (1 << 3)
#define W5500_MR_FARP                   (1 << 1)

// IR / IMR Bits
#define W5500_IR_CONFLICT               (1 << 7)
#define W5500_IR_UNREACH                (1 << 6)
#define W5500_IR_PPPOE                  (1 << 5)
#define W5500_IR_MP                     (1 << 4)

// PHYCFGR Bits
#define W5500_PHYCFGR_RST               (1 << 7)
#define W5500_PHYCFGR_DPX               (1 << 2)
#define W5500_PHYCFGR_SPD               (1 << 1)
#define W5500_PHYCFGR_LNK               (1 << 0)

// ============================================================================
// Socket n Register Offsets (BSB = 4*n + 1)
// ============================================================================
#define W5500_SN_MR                     0x0000  // Socket Mode Register (1 byte)
#define W5500_SN_CR                     0x0001  // Socket Command Register (1 byte)
#define W5500_SN_IR                     0x0002  // Socket Interrupt Register (1 byte, W1C)
#define W5500_SN_SR                     0x0003  // Socket Status Register (1 byte, RO)
#define W5500_SN_PORT                   0x0004  // Source Port Register (2 bytes)
#define W5500_SN_DHAR                   0x0006  // Destination Hardware Address (6 bytes)
#define W5500_SN_DIPR                   0x000C  // Destination IP Address (4 bytes)
#define W5500_SN_DPORT                  0x0010  // Destination Port Register (2 bytes)
#define W5500_SN_MSSR                   0x0012  // Maximum Segment Size (2 bytes)
#define W5500_SN_TOS                    0x0015  // IP Type of Service (1 byte)
#define W5500_SN_TTL                    0x0016  // IP Time to Live (1 byte)
#define W5500_SN_RXBUF_SIZE             0x001E  // RX Buffer Size in KB (1 byte, default 2)
#define W5500_SN_TXBUF_SIZE             0x001F  // TX Buffer Size in KB (1 byte, default 2)
#define W5500_SN_TX_FSR                 0x0020  // TX Free Size Register (2 bytes, RO)
#define W5500_SN_TX_RD                  0x0022  // TX Read Pointer Register (2 bytes, RO)
#define W5500_SN_TX_WR                  0x0024  // TX Write Pointer Register (2 bytes, R/W)
#define W5500_SN_RX_RSR                 0x0026  // RX Received Size Register (2 bytes, RO)
#define W5500_SN_RX_RD                  0x0028  // RX Read Pointer Register (2 bytes, R/W)
#define W5500_SN_RX_WR                  0x002A  // RX Write Pointer Register (2 bytes, RO)
#define W5500_SN_IMR                    0x002C  // Socket Interrupt Mask Register (1 byte)

// Sn_MR Protocol Modes
#define W5500_SN_MR_CLOSED              0x00
#define W5500_SN_MR_TCP                 0x01
#define W5500_SN_MR_UDP                 0x02
#define W5500_SN_MR_MACRAW              0x04

// Sn_CR Commands
#define W5500_SN_CR_OPEN                0x01
#define W5500_SN_CR_LISTEN              0x02
#define W5500_SN_CR_CONNECT             0x04
#define W5500_SN_CR_DISCON              0x08
#define W5500_SN_CR_CLOSE               0x10
#define W5500_SN_CR_SEND                0x20
#define W5500_SN_CR_SEND_MAC            0x21
#define W5500_SN_CR_SEND_KEEP           0x22
#define W5500_SN_CR_RECV                0x40

// Sn_IR / Sn_IMR Bits
#define W5500_SN_IR_SENDOK              (1 << 4)
#define W5500_SN_IR_TIMEOUT             (1 << 3)
#define W5500_SN_IR_RECV                (1 << 2)
#define W5500_SN_IR_DISCON              (1 << 1)
#define W5500_SN_IR_CON                 (1 << 0)

// Sn_SR Status Values
#define W5500_SOCK_CLOSED               0x00
#define W5500_SOCK_INIT                 0x13
#define W5500_SOCK_LISTEN               0x14
#define W5500_SOCK_ESTABLISHED          0x17
#define W5500_SOCK_CLOSE_WAIT           0x1C
#define W5500_SOCK_UDP                  0x22
#define W5500_SOCK_MACRAW               0x42

#define W5500_DUMMY_BYTE 0xFF