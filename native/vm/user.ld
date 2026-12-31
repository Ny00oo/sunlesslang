ENTRY(vm_start)
SECTIONS {
    . = 0x8000000000;
    .text : { KEEP(*(.entry)) *(.text*) *(.rodata*) }
    .forbidden : { *(.data*) *(.bss*) *(.got*) }
    /DISCARD/ : { *(.comment*) *(.note*) *(.eh_frame*) }
    ASSERT(SIZEOF(.forbidden)==0, "VM requires private writable state")
    ASSERT(SIZEOF(.text)<=16384, "VM code quota")
}
