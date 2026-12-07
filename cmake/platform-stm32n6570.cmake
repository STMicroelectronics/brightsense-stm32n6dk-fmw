set(CPU_NAME "cortex-m55")
set(FLOAT_ABI "hard")
set(FPU "fpv5-d16")
set(LINKER_SCRIPT ${PLATFORM_PATH}/FSBL/STM32N657X0HXQ.ld)

add_compile_definitions(
  USE_HAL_DRIVER
  STM32N657xx
  "$<$<CONFIG:COVERAGE>:GCOV_OPT_USE_SEMIHOSTING>"
  __weak=__attribute__\(\(weak\)\)
  __packed=__attribute__\(\(__packed__\)\))

add_compile_options(
  -std=gnu11
  -Wall
  -mthumb
  -mlittle-endian
  -mcpu=${CPU_NAME}
  -mfloat-abi=${FLOAT_ABI}
  -mfpu=${FPU}
  -mcmse
  -MD)

#  ref
add_compile_options(
  "$<$<CONFIG:RELEASE>:-funroll-loops;-finline-functions>"
  "$<$<CONFIG:DEBUG,COVERAGE>:-Og;-g3;-fdata-sections;-ffunction-sections;-fstack-usage>" # ;-fcyclomatic-complexity
)
# need for puncover
add_compile_options(
  "$<$<CONFIG:DEBUG>:-gdwarf-4>"
)

set(
    EXTRA_WARN_FLAG
    -Wextra
    -Wmissing-prototypes
    -Wconversion
    -Wunused
    -Wcast-align
    -Wvla
    -Wno-psabi
    -Wshadow
    -Wpointer-arith
    -Wcast-qual
    -Wno-missing-braces
)

add_link_options(
  -mthumb
  -mcpu=${CPU_NAME}
  -mfloat-abi=${FLOAT_ABI}
  -mlittle-endian
  --specs=nano.specs
  --specs=nosys.specs
  -static
  -T${LINKER_SCRIPT}
  -Wl,--gc-sections
  -Wl,-Map=target.map,--cref
  -Wl,--print-memory-usage
  --stats
)

add_link_options(
  "$<$<CONFIG:COVERAGE>:--specs=rdimon.specs>"
  "$<$<CONFIG:DEBUG,COVERAGE>:-g;>"
)
