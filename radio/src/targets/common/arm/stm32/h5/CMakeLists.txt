set(CPU_FAMILY STM32)
set(MCU cortex-m33)
set(FPU_FLAGS "-mfloat-abi=hard -mfpu=fpv5-sp-d16")

add_definitions(-DSTM32H5)

set(CMSIS_DIR ${THIRDPARTY_DIR}/CMSIS)
include_directories(${CMSIS_DIR}/Include)

set(STM32H5_HAL_DIR ${THIRDPARTY_DIR}/STM32H5xx_HAL_Driver)
set(STM32H5_CMSIS_DIR ${CMSIS_DIR}/Device/ST/STM32H5xx)

if(EXISTS ${STM32H5_CMSIS_DIR}/Include)
  include_directories(${STM32H5_CMSIS_DIR}/Include)
endif()

if(NOT NATIVE_BUILD)
  add_link_options(-mcpu=cortex-m33 -mfloat-abi=hard -mfpu=fpv5-sp-d16)

  if(EXISTS ${STM32H5_HAL_DIR}/Inc AND EXISTS ${STM32H5_CMSIS_DIR}/Include)
    set(STM32CUBE_PREFIX stm32h5xx)
    set(STM32CUBE_DIR ${STM32H5_HAL_DIR})
    include_directories(${STM32CUBE_DIR}/Inc)
    message(STATUS "STM32H5 HAL found at ${STM32H5_HAL_DIR}")
  else()
    message(WARNING "STM32H5 HAL/CMSIS not found (${STM32H5_HAL_DIR}, ${STM32H5_CMSIS_DIR})")
  endif()
endif()

include_directories(targets/common/arm/stm32/h5)

add_library(cmsis INTERFACE)
