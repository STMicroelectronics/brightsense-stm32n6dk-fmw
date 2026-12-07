
## utils content

## cross compile

#---------------------------------------------------------------------------------------
# Prints the section sizes
#---------------------------------------------------------------------------------------
function(print_section_sizes TARGET)
  add_custom_command(
        TARGET ${TARGET}
        POST_BUILD
        WORKING_DIRECTORY
            ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}
        COMMAND
            echo Section size - ${TARGET}
        COMMAND
            ${CMAKE_SIZE_UTIL} ${TARGET}

        )
endfunction()

#---------------------------------------------------------------------------------------
# Creates output in hex format
#---------------------------------------------------------------------------------------
function(create_hex_output TARGET)
    set(target_hex "${TARGET}.hex")
    add_custom_command(
        TARGET ${TARGET}
        POST_BUILD
        WORKING_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}
        COMMENT "build ${target_hex}"
        COMMAND
            ${CMAKE_OBJCOPY} -Oihex ${TARGET} ${target_hex}
        USES_TERMINAL
        VERBATIM
      )

endfunction()

#---------------------------------------------------------------------------------------
# Creates output in binary format
#---------------------------------------------------------------------------------------
function(create_bin_output TARGET)
    set(target_bin "${TARGET}.bin")
     add_custom_command(
        TARGET ${TARGET}
        POST_BUILD
        WORKING_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}
        COMMENT "build ${target_bin}"
        COMMAND
            ${CMAKE_OBJCOPY} -Obinary ${TARGET} ${target_bin}
        USES_TERMINAL
        VERBATIM
    )
endfunction()

#---------------------------------------------------------------------------------------
# Creates output in elf format
#---------------------------------------------------------------------------------------
function(create_elf_output TARGET)
    set(target_elf "${TARGET}.elf")
    add_custom_command(
        TARGET ${TARGET}
        POST_BUILD
        WORKING_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}
        COMMENT "build ${target_elf}"
        # only copy to add extention only use for window
        COMMAND
            ${CMAKE_COMMAND} -E copy ${TARGET} ${target_elf}
        USES_TERMINAL
        VERBATIM
    )
endfunction()

#---------------------------------------------------------------------------------------
# Signs the binary (STM32N6 FSBL) -> TARGET.bin_signed
#---------------------------------------------------------------------------------------
function(create_signed_output TARGET)
    if(NOT STM32_SIGNING_TOOL)
        return()
    endif()
    set(target_bin "${TARGET}.bin")
    set(target_signed "${TARGET}_signed.bin")
    add_custom_command(
        TARGET ${TARGET}
        POST_BUILD
        WORKING_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}
        COMMENT "sign ${target_signed}"
        COMMAND ${CMAKE_COMMAND} -E rm -f ${target_signed}
        COMMAND
            ${STM32_SIGNING_TOOL} -bin ${target_bin} -nk -t fsbl -hv ${STM32_SIGNING_HW_VERSION} -o ${target_signed} ${STM32_SIGNING_ALIGN_FLAG}
        USES_TERMINAL
        VERBATIM
    )
endfunction()


function(platform_custom_output TARGET)
  #set_target_properties(${TARGET} PROPERTIES SUFFIX ".elf") # set extention elf to output (window need)

    print_section_sizes(${TARGET})
    create_elf_output(${TARGET})
    create_bin_output(${TARGET})
    create_hex_output(${TARGET})
    create_signed_output(${TARGET})
endfunction()
