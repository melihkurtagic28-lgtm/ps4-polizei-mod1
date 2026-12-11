/* ==========================================================================
 *  linker.x  -  linker script for a PIE PS4 payload
 * --------------------------------------------------------------------------
 *  Used by: ld.lld -T linker.x -o PS4_Polizei_Mod.bin
 *
 *  A payload is a free-standing PIE module loaded into the game process.
 *  If your OpenOrbis version ships its own link.x, keep the segment names
 *  and flags from that file and merge the section list below into it.
 * ========================================================================== */

OUTPUT_FORMAT("elf64-x86-64")
OUTPUT_ARCH(i386:x86-64)
ENTRY(_start)

PHDRS
{
    text PT_LOAD FLAGS(5);   /* R + X */
    data PT_LOAD FLAGS(6);   /* R + W */
}

SECTIONS
{
    . = SIZEOF_HEADERS;

    .text : ALIGN(16)
    {
        *(.text.start)
        *(.text.start.*)
        *(.text)
        *(.text.*)
        *(.rodata)
        *(.rodata.*)
    } :text

    .data : ALIGN(16)
    {
        *(.data)
        *(.data.*)
        *(.got)
        *(.got.*)
        *(.got.plt)
    } :data

    .bss : ALIGN(16)
    {
        *(.bss)
        *(.bss.*)
        *(COMMON)
    } :data

    /* Not needed in a payload: no unwinder, no comments, no notes. */
    /DISCARD/ :
    {
        *(.eh_frame)
        *(.eh_frame_hdr)
        *(.comment)
        *(.note)
        *(.note.*)
        *(.interp)
        *(.dynsym)
        *(.dynstr)
        *(.dynamic)
    }
}
