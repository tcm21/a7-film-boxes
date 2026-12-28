ENTRY(first)
SECTIONS { . = 0; .text : { *(.text.first) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4096); } .bss ALIGN(4096) : { bss_start = .; *(.bss*) *(COMMON) . = ALIGN(4096); bss_end = .; } /DISCARD/ : { *(.ARM.*) *(.comment) *(.note*) } }
