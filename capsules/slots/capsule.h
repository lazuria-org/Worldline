/* slots BUTTON INDEX STACK...  ->  one comma-separated line of resulting stacks.
 * 27 storage, 36 player (hotbar first), 4 armor, 1 cursor. Each stack is "-" or
 * kind:count:metadata. Kind 1..65535, count 1..64, metadata 0..65535.
 * Left/right on slots 0..62. Armor is observed only. Compatible stacks share
 * kind and metadata and have a 64-unit limit in this experiment.
 * All input is borrowed for one call. Exit 2 on invalid input or output failure. */
