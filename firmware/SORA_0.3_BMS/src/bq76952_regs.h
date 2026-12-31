#pragma once
/*
 * TI BQ76952 Register, Subcommand, and Data Memory Definitions
 * Cross-verified against TI TRM SLUUBY2B and LibreSolar/bms-firmware bq769x2_registers.h.
 */

#include <cstdint>

namespace sora {
namespace bq {

static constexpr uint8_t I2C_ADDR_7BIT = 0x08;
static constexpr uint16_t EXPECTED_DEVICE_NUMBER = 0x7695;

// --- Direct Commands (0x00 .. 0x7F) ---
static constexpr uint8_t CMD_CONTROL_STATUS    = 0x00;
static constexpr uint8_t CMD_SAFETY_ALERT_A    = 0x02;
static constexpr uint8_t CMD_SAFETY_STATUS_A   = 0x03;
static constexpr uint8_t CMD_SAFETY_ALERT_B    = 0x04;
static constexpr uint8_t CMD_SAFETY_STATUS_B   = 0x05;
static constexpr uint8_t CMD_SAFETY_ALERT_C    = 0x06;
static constexpr uint8_t CMD_SAFETY_STATUS_C   = 0x07;
static constexpr uint8_t CMD_BATTERY_STATUS    = 0x12;
static constexpr uint8_t CMD_VOLTAGE_CELL_1    = 0x14; // +2 per cell up to Cell 16 (0x32)
static constexpr uint8_t CMD_VOLTAGE_CELL_16   = 0x32;
static constexpr uint8_t CMD_VOLTAGE_STACK     = 0x34; // 10 mV / LSB (DA_CONFIG=0x06)
static constexpr uint8_t CMD_VOLTAGE_PACK      = 0x36; // 10 mV / LSB
static constexpr uint8_t CMD_VOLTAGE_LD        = 0x38; // 10 mV / LSB (monitors /CHG_IN+ on SORA 0.3!)
static constexpr uint8_t CMD_CURRENT_CC2       = 0x3A; // 10 mA / LSB signed (DA_CONFIG=0x06)
static constexpr uint8_t CMD_SUBCMD_LOWER      = 0x3E;
static constexpr uint8_t CMD_SUBCMD_UPPER      = 0x3F;
static constexpr uint8_t CMD_SUBCMD_DATA_START = 0x40;
static constexpr uint8_t CMD_SUBCMD_CHECKSUM   = 0x60;
static constexpr uint8_t CMD_SUBCMD_LENGTH     = 0x61;
static constexpr uint8_t CMD_ALARM_STATUS      = 0x62;
static constexpr uint8_t CMD_ALARM_RAW_STATUS  = 0x64;
static constexpr uint8_t CMD_ALARM_ENABLE      = 0x66;
static constexpr uint8_t CMD_TEMP_INT          = 0x68; // 0.1 K / LSB
static constexpr uint8_t CMD_TEMP_CFETOFF      = 0x6A; // SORA 0.3: /TEMP3 (Pack NTC #3)
static constexpr uint8_t CMD_TEMP_DFETOFF      = 0x6C; // SORA 0.3: /TEMP_SHUNT (RT2)
static constexpr uint8_t CMD_TEMP_TS1          = 0x70; // SORA 0.3: /TEMP1 (Pack NTC #1)
static constexpr uint8_t CMD_TEMP_TS2          = 0x72; // SORA 0.3: /WAKE (S1 shutdown wake, NOT thermistor)
static constexpr uint8_t CMD_TEMP_TS3          = 0x74; // SORA 0.3: /TEMP2 (Pack NTC #2)
static constexpr uint8_t CMD_TEMP_DCHG         = 0x78; // SORA 0.3: /TEMP_FETS (RT1 MOSFET NTC -> OTF!)
static constexpr uint8_t CMD_FET_STATUS        = 0x7F;

// --- Command-Only & Data Subcommands ---
static constexpr uint16_t SUBCMD_DEVICE_NUMBER   = 0x0001;
static constexpr uint16_t SUBCMD_FW_VERSION      = 0x0002;
static constexpr uint16_t SUBCMD_SHUTDOWN        = 0x0010; // Send TWICE within 4 s for Ship Mode!
static constexpr uint16_t SUBCMD_RESET           = 0x0012;
static constexpr uint16_t SUBCMD_FET_ENABLE      = 0x0022;
static constexpr uint16_t SUBCMD_MFG_STATUS      = 0x0057;
static constexpr uint16_t SUBCMD_CB_ACTIVE_CELLS = 0x0083;
static constexpr uint16_t SUBCMD_SET_CFGUPDATE   = 0x0090;
static constexpr uint16_t SUBCMD_EXIT_CFGUPDATE  = 0x0092;
static constexpr uint16_t SUBCMD_DSG_PDSG_OFF    = 0x0093;
static constexpr uint16_t SUBCMD_CHG_PCHG_OFF    = 0x0094;
static constexpr uint16_t SUBCMD_ALL_FETS_OFF    = 0x0095;
static constexpr uint16_t SUBCMD_ALL_FETS_ON     = 0x0096;
static constexpr uint16_t SUBCMD_FET_CONTROL     = 0x0097; // bit0=DSG_OFF, bit1=PDSG_OFF, bit2=CHG_OFF, bit3=PCHG_OFF
static constexpr uint16_t SUBCMD_SLEEP_DISABLE   = 0x009A;
static constexpr uint16_t SUBCMD_OCDL_RECOVER    = 0x009B;
static constexpr uint16_t SUBCMD_SCDL_RECOVER    = 0x009C;

// --- Data Memory Registers (0x9180 .. 0x9343) ---
static constexpr uint16_t DM_CC_GAIN              = 0x91A8; // float32: 7568.4f / R_shunt_uOhm
static constexpr uint16_t DM_CAPACITY_GAIN        = 0x91AC; // float32: CC_GAIN * 298261.6178f
static constexpr uint16_t DM_POWER_CONFIG         = 0x9234; // u16
static constexpr uint16_t DM_REG12_CONFIG         = 0x9236; // u8 (0x00 on SORA 0.3 external buck)
static constexpr uint16_t DM_REG0_CONFIG          = 0x9237; // u8 (0x00 on SORA 0.3 external buck)
static constexpr uint16_t DM_PROT_CONF            = 0x925F; // u16 (LD recovery bits = 0 on SORA 0.3!)
static constexpr uint16_t DM_PROT_ENABLED_A       = 0x9261; // u8: bit7=SCD,6=OCD2,5=OCD1,4=OCC,3=COV,2=CUV
static constexpr uint16_t DM_PROT_ENABLED_B       = 0x9262; // u8: bit7=OTF,6=OTINT,5=OTD,4=OTC,2=UTINT,1=UTD,0=UTC
static constexpr uint16_t DM_PROT_ENABLED_C       = 0x9263; // u8: bit6=SCDL,5=OCDL,4=COVL
static constexpr uint16_t DM_PROT_CHG_FET_A       = 0x9265;
static constexpr uint16_t DM_PROT_CHG_FET_B       = 0x9266;
static constexpr uint16_t DM_PROT_DSG_FET_A       = 0x9269;
static constexpr uint16_t DM_PROT_DSG_FET_B       = 0x926A;
static constexpr uint16_t DM_PROT_BODY_DIODE_TH   = 0x9273; // i16 mA
static constexpr uint16_t DM_ALARM_DEFAULT_MASK   = 0x926D; // u16
static constexpr uint16_t DM_SF_ALERT_MASK_A      = 0x926F;
static constexpr uint16_t DM_SF_ALERT_MASK_B      = 0x9270;
static constexpr uint16_t DM_SF_ALERT_MASK_C      = 0x9271;

// Voltage & Current Protections
static constexpr uint16_t DM_CUV_THRESHOLD        = 0x9275; // u8 * 50.6 mV
static constexpr uint16_t DM_CUV_DELAY            = 0x9276; // u16 * 3.3 ms
static constexpr uint16_t DM_CUV_RECOV_HYST       = 0x927B; // u8 * 50.6 mV
static constexpr uint16_t DM_COV_THRESHOLD        = 0x9278; // u8 * 50.6 mV
static constexpr uint16_t DM_COV_DELAY            = 0x9279; // u16 * 3.3 ms
static constexpr uint16_t DM_COV_RECOV_HYST       = 0x927C; // u8 * 50.6 mV
static constexpr uint16_t DM_OCC_THRESHOLD        = 0x9280; // u8 * 2 mV across R_shunt
static constexpr uint16_t DM_OCC_DELAY            = 0x9281; // u8 * 3.3 ms
static constexpr uint16_t DM_OCD1_THRESHOLD       = 0x9282; // u8 * 2 mV across R_shunt
static constexpr uint16_t DM_OCD1_DELAY           = 0x9283; // u8 * 3.3 ms
static constexpr uint16_t DM_OCD2_THRESHOLD       = 0x9284; // u8 * 2 mV
static constexpr uint16_t DM_OCD2_DELAY           = 0x9285; // u8 * 3.3 ms
static constexpr uint16_t DM_SCD_THRESHOLD        = 0x9286; // u8 index into SCD_MV_TABLE
static constexpr uint16_t DM_SCD_DELAY            = 0x9287; // u8 * 15 us (delay = (val-1)*15 us)
static constexpr uint16_t DM_SCD_RECOV_TIME       = 0x9294; // u8 s
static constexpr uint16_t DM_OCDL_LATCH_LIMIT     = 0x928F; // u8
static constexpr uint16_t DM_OCDL_RECOV_TIME      = 0x9291; // u8 s (0 = latch until host recover!)
static constexpr uint16_t DM_SCDL_LATCH_LIMIT     = 0x9295; // u8 (1 = latch immediately on SCD!)
static constexpr uint16_t DM_SCDL_RECOV_TIME      = 0x9297; // u8 s (0 = latch until host recover!)

// Temperature Protections (int8_t degC)
static constexpr uint16_t DM_OTC_THRESHOLD        = 0x929A;
static constexpr uint16_t DM_OTC_DELAY            = 0x929B;
static constexpr uint16_t DM_OTC_RECOVERY         = 0x929C;
static constexpr uint16_t DM_OTD_THRESHOLD        = 0x929D;
static constexpr uint16_t DM_OTD_DELAY            = 0x929E;
static constexpr uint16_t DM_OTD_RECOVERY         = 0x929F;
static constexpr uint16_t DM_OTF_THRESHOLD        = 0x92A0;
static constexpr uint16_t DM_OTF_DELAY            = 0x92A1;
static constexpr uint16_t DM_OTF_RECOVERY         = 0x92A2;
static constexpr uint16_t DM_OTINT_THRESHOLD      = 0x92A3;
static constexpr uint16_t DM_OTINT_DELAY          = 0x92A4;
static constexpr uint16_t DM_OTINT_RECOVERY       = 0x92A5;
static constexpr uint16_t DM_UTC_THRESHOLD        = 0x92A6;
static constexpr uint16_t DM_UTC_DELAY            = 0x92A7;
static constexpr uint16_t DM_UTC_RECOVERY         = 0x92A8;
static constexpr uint16_t DM_UTD_THRESHOLD        = 0x92A9;
static constexpr uint16_t DM_UTD_DELAY            = 0x92AA;
static constexpr uint16_t DM_UTD_RECOVERY         = 0x92AB;

// Pin & Cell & FET & Balancing Config
static constexpr uint16_t DM_CONF_CFETOFF         = 0x92FA;
static constexpr uint16_t DM_CONF_DFETOFF         = 0x92FB;
static constexpr uint16_t DM_CONF_ALERT           = 0x92FC;
static constexpr uint16_t DM_CONF_TS1             = 0x92FD;
static constexpr uint16_t DM_CONF_TS2             = 0x92FE;
static constexpr uint16_t DM_CONF_TS3             = 0x92FF;
static constexpr uint16_t DM_CONF_HDQ             = 0x9300;
static constexpr uint16_t DM_CONF_DCHG            = 0x9301;
static constexpr uint16_t DM_CONF_DDSG            = 0x9302;
static constexpr uint16_t DM_DA_CONFIG            = 0x9303;
static constexpr uint16_t DM_VCELL_MODE           = 0x9304; // 0x8FFF for SORA 0.3 13S!
static constexpr uint16_t DM_FET_OPTIONS          = 0x9308; // 0x1D = auto PDSG + HOST_FET_EN + SFET
static constexpr uint16_t DM_FET_PDSG_TIMEOUT     = 0x930E; // 10 ms / LSB (15 = 150 ms)
static constexpr uint16_t DM_FET_PDSG_STOP_DV     = 0x930F; // 10 mV / LSB (50 = 500 mV)
static constexpr uint16_t DM_DSG_CURR_TH          = 0x9310; // userA (10 mA)
static constexpr uint16_t DM_CHG_CURR_TH          = 0x9312; // userA (10 mA)
static constexpr uint16_t DM_CBAL_CONF            = 0x9335; // 0x03 = CB_CHG | CB_RLX
static constexpr uint16_t DM_CBAL_MIN_CELL_TEMP   = 0x9336;
static constexpr uint16_t DM_CBAL_MAX_CELL_TEMP   = 0x9337;
static constexpr uint16_t DM_CBAL_MAX_INT_TEMP    = 0x9338; // 75 C max die temp on SORA 0.3!
static constexpr uint16_t DM_CBAL_INTERVAL        = 0x9339; // s
static constexpr uint16_t DM_CBAL_MAX_CELLS       = 0x933A; // 3 cells max simultaneously
static constexpr uint16_t DM_CBAL_CHG_MIN_CELL_V  = 0x933B; // mV
static constexpr uint16_t DM_CBAL_CHG_MIN_DELTA   = 0x933D; // mV
static constexpr uint16_t DM_CBAL_CHG_STOP_DELTA  = 0x933E; // mV
static constexpr uint16_t DM_CBAL_RLX_MIN_CELL_V  = 0x933F; // mV
static constexpr uint16_t DM_CBAL_RLX_MIN_DELTA   = 0x9341; // mV
static constexpr uint16_t DM_CBAL_RLX_STOP_DELTA  = 0x9342; // mV

// Bitmasks for SAFETY_STATUS_A (0x03)
static constexpr uint8_t SAF_A_CUV  = (1u << 2);
static constexpr uint8_t SAF_A_COV  = (1u << 3);
static constexpr uint8_t SAF_A_OCC  = (1u << 4);
static constexpr uint8_t SAF_A_OCD1 = (1u << 5);
static constexpr uint8_t SAF_A_OCD2 = (1u << 6);
static constexpr uint8_t SAF_A_SCD  = (1u << 7);

// Bitmasks for SAFETY_STATUS_B (0x05)
static constexpr uint8_t SAF_B_UTC   = (1u << 0);
static constexpr uint8_t SAF_B_UTD   = (1u << 1);
static constexpr uint8_t SAF_B_UTINT = (1u << 2);
static constexpr uint8_t SAF_B_OTC   = (1u << 4);
static constexpr uint8_t SAF_B_OTD   = (1u << 5);
static constexpr uint8_t SAF_B_OTINT = (1u << 6);
static constexpr uint8_t SAF_B_OTF   = (1u << 7);

// Bitmasks for SAFETY_STATUS_C (0x07)
static constexpr uint8_t SAF_C_COVL = (1u << 4);
static constexpr uint8_t SAF_C_OCDL = (1u << 5);
static constexpr uint8_t SAF_C_SCDL = (1u << 6);

// Bitmasks for FET_STATUS (0x7F)
static constexpr uint8_t FET_STAT_CHG  = (1u << 0);
static constexpr uint8_t FET_STAT_PCHG = (1u << 1);
static constexpr uint8_t FET_STAT_DSG  = (1u << 2);
static constexpr uint8_t FET_STAT_PDSG = (1u << 3);

// Bitmasks for FET_CONTROL (subcmd 0x0097) — NOTE INVERTED SEMANTICS (1 = FORCE OFF)!
static constexpr uint8_t FET_CTRL_DSG_OFF  = (1u << 0);
static constexpr uint8_t FET_CTRL_PDSG_OFF = (1u << 1);
static constexpr uint8_t FET_CTRL_CHG_OFF  = (1u << 2);
static constexpr uint8_t FET_CTRL_PCHG_OFF = (1u << 3);

// Bitmasks for BATTERY_STATUS (0x12)
static constexpr uint16_t BAT_STAT_CFGUPDATE = (1u << 0);
static constexpr uint16_t BAT_STAT_POR       = (1u << 3);
static constexpr uint16_t BAT_STAT_SD_CMD    = (1u << 13);

// SCD voltage threshold lookup table (mV across R_shunt)
static constexpr uint16_t SCD_MV_TABLE[16] = {
    10, 20, 40, 60, 80, 100, 125, 150, 175, 200, 250, 300, 350, 400, 450, 500
};

// SORA 0.3 13S physical cell channel mapping on BQ76952 (VC1..VC12, VC16)
static constexpr uint16_t SORA_VCELL_MODE_13S = 0x8FFF;
static constexpr uint8_t  SORA_CELL_CHANNELS[13] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 15
};

} // namespace bq
} // namespace sora
