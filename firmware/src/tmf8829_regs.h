#ifndef TMF8829_REGS_H
#define TMF8829_REGS_H

#define REG_APP_ID                     0x00
#define REG_CMD_STAT                   0x08
#define REG_CID_RID                    0x20
#define REG_CFG_PERIOD_MS              0x22
#define REG_CFG_KILO_ITERATIONS        0x24
#define REG_CFG_DUMP_HISTOGRAMS        0x2b
#define REG_CFG_VCSEL_ON               0x30
#define REG_HISTOGRAM_BINS             0x40
#define REG_BIN_SHIFT                  0x42
#define REG_INT_STATUS                 0xe1
#define REG_INT_ENAB                   0xe2
#define REG_ENABLE                     0xf8
#define REG_FIFOSTATUS                 0xfa
#define REG_FIFO                       0xff

#define APP_ID_APPLICATION             0x01
#define APP_ID_BOOTLOADER              0x80

#define ENABLE_PON                     0x04
#define ENABLE_POWERUP_MASK            0x70
#define ENABLE_POWERUP_RAM             0x20
#define ENABLE_CPU_READY               0x80

#define BL_CMD_START_RAM_APP           0x16
#define BL_CMD_I2C_OFF                 0x22
#define BL_CMD_W_FIFO_BOTH             0x45

#define CMD_MEASURE                    0x10
#define CMD_WRITE_PAGE                 0x15
#define CMD_LOAD_CONFIG_PAGE           0x16
#define CMD_LOAD_CFG_8X8_HIGH_ACCURACY 0x42
#define CMD_STOP                       0xff

#define STAT_OK                        0x00
#define STAT_ACCEPTED                  0x01
#define STAT_ERR_LAST                  0x0f

#define INT_RESULT                     0x01
#define INT_HISTOGRAM                  0x08
#define INT_ALL                        0x0f

#define FRAME_ID_MASK                  0xf0
#define FRAME_ID_RESULT                0x10
#define FRAME_ID_HISTOGRAM             0x20
#define FRAME_EOF                      0xe0f7
#define FRAME_STATUS_ABORTED           0xc0
#define FIFO_SIZE                      8192

#endif
