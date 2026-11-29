set(PREFIX "$ENV{HOME}/arm-gnu-toolchain-15.3.rel2-x86_64-arm-none-eabi/bin/arm-none-eabi")

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(CMAKE_C_COMPILER "${PREFIX}-gcc")
set(CMAKE_CXX_COMPILER "${PREFIX}-g++")

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
