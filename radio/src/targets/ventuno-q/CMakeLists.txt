option(PXX1 "PXX1 protocol support" OFF)
option(PXX2 "PXX2 protocol support" OFF)
option(AFHDS3 "AFHDS3 TX Module" OFF)
option(MULTIMODULE "DIY Multiprotocol TX Module" OFF)
option(GHOST "Ghost TX Module" OFF)

set(CPU_TYPE STM32H5)
set(CPU_TYPE_FULL STM32H5F5xx)
set(HSE_VALUE 25000000)
set(FLAVOUR ventuno_q)
set(HW_DESC_JSON ventuno-q.json)
set(TARGET_DIR ventuno-q)
set(TARGET_LINKER_DIR stm32h5f5)
set(SIZE_TARGET_MEM_DEFINE "MEM_SIZE_SRAM=1536")

set(GUI_DIR 128x64)
set(BITMAPS_DIR 128x64)
set(BITMAPS_TARGET 9x_bitmaps)
set(FONTS_TARGET 9x_fonts_1bit)
set(RADIO_DEPENDENCIES ${RADIO_DEPENDENCIES} ${BITMAPS_TARGET})

set(SDCARD YES)
set(STORAGE_MODELSLIST YES)
set(PPM_LIMITS_SYMETRICAL YES)
set(HARDWARE_EXTERNAL_MODULE YES)
set(HAPTIC YES)

add_definitions(
  -DPCBVENTUNO_Q
  -DSTM32H5
  -DSTM32H5F5xx
  -DHARDWARE_KEYS
)

set(TARGET_SRC_DIR targets/${TARGET_DIR})
include_directories(${RADIO_SRC_DIR}/ipc)

set(BOARD_COMMON_SRC
  ${TARGET_SRC_DIR}/board.cpp
  ${TARGET_SRC_DIR}/ipc_bridge.cpp
  ${RADIO_SRC_DIR}/ipc/ventuno_ipc.c
  ${RADIO_SRC_DIR}/ipc/ventuno_ipc_link.c
  ${RADIO_SRC_DIR}/ipc/ventuno_ipc_bridge.c
)

add_library(board_bl OBJECT EXCLUDE_FROM_ALL
  ${BOARD_COMMON_SRC}
)
set(BOOTLOADER_SRC ${BOOTLOADER_SRC} $<TARGET_OBJECTS:board_bl>)

add_library(board OBJECT EXCLUDE_FROM_ALL
  ${BOARD_COMMON_SRC}
)
set(FIRMWARE_SRC ${FIRMWARE_SRC} $<TARGET_OBJECTS:board>)

if(NOT NATIVE_BUILD)
  message(WARNING "STM32H5 HAL/CMSIS is not vendored; VENTUNO_Q firmware cannot be linked.")
endif()
