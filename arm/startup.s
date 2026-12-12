        PRESERVE8
        THUMB
        AREA RESET, DATA, READONLY
        EXPORT __Vectors
__Vectors
        DCD 0x20005000
        DCD Reset_Handler
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault
        DCD Fault

        AREA |.text|, CODE, READONLY
        IMPORT __main
        EXPORT Reset_Handler
Reset_Handler PROC
        CPSID I
        B __main
        ENDP
Fault   PROC
        B .
        ENDP
        END

