#pragma once

typedef enum
{
    ST730X_CMD_NOP = 0x00,           // No Operation
    ST730X_CMD_SWRESET = 0x01,       // Software Reset
    ST730X_CMD_RDDID = 0x04,         // Read Display ID
    ST730X_CMD_RDDST = 0x09,         // Read Display Status
    ST730X_CMD_RDDPM = 0x0A,         // Read Display Power Mode
    ST730X_CMD_SLPIN = 0x10,         // Sleep in
    ST730X_CMD_SLPOUT = 0x11,        // Sleep Out
    ST730X_CMD_PTLON = 0x12,         // Partial On
    ST730X_CMD_PTLOFF = 0x13,        // Partial Off
    ST730X_CMD_INVOFF = 0x20,        // Display Inversion Off
    ST730X_CMD_INVON = 0x21,         // Display Inversion On
    ST730X_CMD_DISPOFF = 0x28,       // Display Off
    ST730X_CMD_DISPON = 0x29,        // Display On
    ST730X_CMD_CASET = 0x2A,         // Column Address Set
    ST730X_CMD_RASET = 0x2B,         // Row Address Set
    ST730X_CMD_RAMWR = 0x2C,         // Memory Write
    ST730X_CMD_RAMRD = 0x2E,         // Memory Read
    ST730X_CMD_TEOFF = 0x34,         // Tearing Effect Line OFF
    ST730X_CMD_TEON = 0x35,          // Tearing Effect Line On
    ST730X_CMD_MADCTL = 0x36,        // Memory Data Access Control
    ST730X_CMD_VSCSAD = 0x37,        // Vertical Scroll Start Address of RAM
    ST730X_CMD_HPM = 0x38,           // High Power Mode ON
    ST730X_CMD_LPM = 0x39,           // Low Power Mode ON
    ST730X_CMD_DTFORM = 0x3A,        // Data Format Select
    ST730X_CMD_WRMEMC = 0x3C,        // Write Memory Continue
    ST730X_CMD_RDMEMC = 0x3E,        // Read Memory Continue
    ST730X_CMD_TESCAN = 0x44,        // Set Tear Scanline
    ST730X_CMD_GTCON = 0x62,         // Gate Timing Control
    ST730X_CMD_GATESET = 0xB0,       // Gate Line Setting
    ST730X_CMD_FSTCOM = 0xB1,        // First Gate Setting
    ST730X_CMD_FRCTRL = 0xB2,        // Frame Rate Control
    ST730X_CMD_GTUPEQH = 0xB3,       // Update Period Gate EQ Control in HPM
    ST730X_CMD_GTUPEQL = 0xB4,       // Update Period Gate EQ Control in LPM
    ST730X_CMD_SOUEQ = 0xB7,         // Source EQ Enable
    ST730X_CMD_PNLSET = 0xB8,        // Panel Setting
    ST730X_CMD_GAMAMS = 0xB9,        // Gamma Mode Setting
    ST730X_CMD_CLRAM = 0xBB,         // Enable Clear RAM
    ST730X_CMD_GSMODE = 0xBD,        // Gate Scan Mode (Panel Layout) Select
    ST730X_CMD_GCTRL = 0xC0,         // Gate Voltage Control
    ST730X_CMD_VSHPCTRL = 0xC1,      // Source High Positive Voltage Control
    ST730X_CMD_VSLPCTRL = 0xC2,      // Source Low Positive Voltage Control
    ST730X_CMD_VSHNCTRL = 0xC4,      // Source High Negative Voltage Control
    ST730X_CMD_VSLNCTRL = 0xC5,      // Source Low Negative Voltage Control
    ST730X_CMD_PowerModeCTRL = 0xC7, // Ultra Low Power Mode Setting
    ST730X_CMD_VSIKCTRL = 0xC8,      // Source Gamma Voltage Control
    ST730X_CMD_VSHLSEL = 0xC9,       // Source Voltage Select
    ST730X_CMD_ID1SET = 0xCA,        // ID1 Setting
    ST730X_CMD_ID2SET = 0xCB,        // ID2 Setting
    ST730X_CMD_ID3SET = 0xCC,        // ID3 Setting
    ST730X_CMD_AUTOPWRCTRL = 0xD0,   // Enable Auto Power Down
    ST730X_CMD_BSTEN = 0xD1,         // Booster Enable
    ST730X_CMD_NVMLOADCTRL = 0xD6,   // NVM Load Control
    ST730X_CMD_OSCSET = 0xD8,        // OSC Setting
    ST730X_CMD_RDID1 = 0xDA,         // Read ID1
    ST730X_CMD_RDID2 = 0xDB,         // Read ID2
    ST730X_CMD_RDID3 = 0xDC,         // Read ID3
    ST730X_CMD_NVMRD = 0xE9,         // NVM Data Read
    ST730X_CMD_EXTBCTRL = 0xEC,      // EXTB Control
    ST730X_CMD_NVMCTRL1 = 0xF8,      // NVM WR/RD Control
    ST730X_CMD_NVMCTRL2 = 0xFA,      // NVM Program Setting
    ST730X_CMD_NVMRDEN = 0xFB,       // NVM Read Enable
    ST730X_CMD_NVMPROM = 0xFC,       // NVM Program Enable
} st730x_command_t;

typedef enum
{
    ST730X_STATUS_BSTON = ((1 << 7) << 16),
    ST730X_STATUS_MY = ((1 << 6) << 16),
    ST730X_STATUS_MX = ((1 << 5) << 16),
    ST730X_STATUS_MV = ((1 << 4) << 16),
    ST730X_STATUS_GS = ((1 << 2) << 16),
    ST730X_STATUS_DO = ((1 << 1) << 16),
    ST730X_STATUS_M8C = ((1 << 7) << 8),
    ST730X_STATUS_XDE = ((1 << 6) << 8),
    ST730X_STATUS_RGB64 = ((1 << 5) << 8),
    ST730X_STATUS_BPS = ((1 << 4) << 8),
    ST730X_STATUS_LPM = ((1 << 3) << 8),
    ST730X_STATUS_PTLON = ((1 << 2) << 8),
    ST730X_STATUS_SLOUT = ((1 << 1) << 8),
    ST730X_STATUS_NORON = ((1 << 0) << 8),
    ST730X_STATUS_VSON = (1 << 7),
    ST730X_STATUS_INVON = (1 << 5),
    ST730X_STATUS_DISON = (1 << 2),
    ST730X_STATUS_TEON = (1 << 1),
} st730x_status_t;
