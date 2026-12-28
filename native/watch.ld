SECTIONS { . = 0; .text : { *(.text.first) *(.text*) } /DISCARD/ : { *(.ARM.*) *(.comment) *(.note*) } }
