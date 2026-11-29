# MIDL finds cl.exe through PATH, avoiding quoting issues with /cpp_cmd.
# MIDL знаходить cl.exe через PATH, що усуває проблеми з лапками в /cpp_cmd.
set(ENV{PATH} "${COMPILER_DIRECTORY};$ENV{PATH}")
execute_process(COMMAND "${MIDL}" /nologo /env "${ARCH}"
    /I "${SDK_INCLUDE}/um" /I "${SDK_INCLUDE}/shared"
    /out "${OUTPUT_DIRECTORY}" /tlb declension.tlb /h declension_h.h
    declension.idl
    COMMAND_ERROR_IS_FATAL ANY)
