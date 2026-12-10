# SPDX-License-Identifier: MPL-2.0
file(READ "${RTG3D_PRAGMAS}" header)

function(check_vector name offset registers)
    string(FIND "${header}" "amicall(RTG3DBase, ${offset}, ${name}(${registers}))" position)
    if(position EQUAL -1)
        message(FATAL_ERROR "${name} vector offset or register assignment changed")
    endif()
endfunction()

check_vector(RTG3DRegisterProvider 0x1e a0)
check_vector(RTG3DUnregisterProvider 0x24 a0)
check_vector(RTG3DOpen 0x2a "a0,a1")
check_vector(RTG3DClose 0x30 a0)
check_vector(RTG3DQueryMode 0x36 d0)
