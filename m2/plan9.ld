ENTRY(_start)
PHDRS { text PT_LOAD FLAGS(5); data PT_LOAD FLAGS(6); }
SECTIONS {
	. = 0x200028;
	.text : { *(.text .text.*) } :text
	.rodata : { *(.rodata .rodata.*) } :text
	.init_array : {
		__init_array_start = .;
		KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*)))
		KEEP(*(.init_array))
		__init_array_end = .;
	} :text
	. = ALIGN(0x200000);
	.data : { *(.data .data.*) *(.got .got.plt) } :data
	.bss : { *(.bss .bss.*) *(COMMON) } :data
	end = .;
	/DISCARD/ : { *(.eh_frame) *(.note*) *(.comment) }
}
