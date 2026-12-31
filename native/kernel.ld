ENTRY(start)
PHDRS {
    text PT_LOAD FLAGS(5);
    ro PT_LOAD FLAGS(4);
}
SECTIONS {
    . = 0x2000000;
    .text : { KEEP(*(.entry)) *(.text*) } :text
    . = ALIGN(4096);
    .rodata : { *(.rodata*) } :ro
    /DISCARD/ : { *(.comment*) *(.note*) *(.eh_frame*) }
    ASSERT(. <= (DEFINED(desktop_build) ? 0x2014000 : 0x2010000), "kernel exceeds boot slot")
}
