/* What a block is like, whoever made it and wherever it stands. What it does is up to the capsules that know blocks. */
#ifndef WL_BLOCK_H
#define WL_BLOCK_H
#include "../base/capsule.h"

enum {
  AIR,
  STONE, GRASS, DIRT, COBBLESTONE, PLANKS, SAPLING, BEDROCK, WATER_MOVING, WATER_STILL, LAVA_MOVING, LAVA_STILL,
  SAND, GRAVEL, GOLD_ORE, IRON_ORE, COAL_ORE, LOG, LEAVES, SPONGE, GLASS, LAPIS_ORE, LAPIS_BLOCK, DISPENSER,
  SANDSTONE, NOTE_BLOCK, BED, POWERED_RAIL, DETECTOR_RAIL, STICKY_PISTON, COBWEB, TALL_GRASS, DEAD_BUSH, PISTON,
  PISTON_HEAD, WOOL, PISTON_MOVING, DANDELION, ROSE, BROWN_MUSHROOM, RED_MUSHROOM, GOLD_BLOCK, IRON_BLOCK,
  DOUBLE_SLAB, SLAB, BRICKS, TNT, BOOKSHELF, MOSSY_COBBLESTONE, OBSIDIAN, TORCH, FIRE, SPAWNER, WOODEN_STAIRS, CHEST,
  REDSTONE_WIRE, DIAMOND_ORE, DIAMOND_BLOCK, WORKBENCH, WHEAT, FARMLAND, FURNACE, LIT_FURNACE, SIGN_POST,
  WOODEN_DOOR, LADDER, RAIL, STONE_STAIRS, WALL_SIGN, LEVER, STONE_PLATE, IRON_DOOR, WOODEN_PLATE, REDSTONE_ORE,
  LIT_REDSTONE_ORE, REDSTONE_TORCH_OFF, REDSTONE_TORCH, BUTTON, SNOW, ICE, SNOW_BLOCK, CACTUS, CLAY, REEDS, JUKEBOX,
  FENCE, PUMPKIN, NETHERRACK, SOUL_SAND, GLOWSTONE, PORTAL, LIT_PUMPKIN, CAKE, REPEATER_OFF, REPEATER, LOCKED_CHEST,
  TRAPDOOR,
};
enum {
  OF_AIR, OF_TURF, OF_GROUND, OF_WOOD, OF_ROCK, OF_IRON, OF_WATER, OF_LAVA, OF_LEAVES, OF_PLANTS, OF_SPONGE,
  OF_CLOTH, OF_FLAME, OF_SAND, OF_CIRCUITS, OF_GLASS, OF_TNT, OF_CORAL, OF_ICE, OF_SNOW, OF_PACKED_SNOW, OF_CACTUS,
  OF_CLAY, OF_PUMPKIN, OF_PORTAL, OF_CAKE, OF_WEB, OF_PISTON,
};
enum { MOVES, BREAKS, STAYS }; /* when a piston pushes it */

typedef struct {
  bool liquid, solid, stops, shades, burns, gives_way, opaque, by_hand; /* stops: nobody walks into it; gives_way: a block may be put in its place */
  uint8_t push;
} material;

typedef struct {
  float hardness, resistance, slip; /* a hardness below 0 never breaks */
  uint8_t dims, glow;               /* light it takes away and light it gives */
  uint8_t catches, burns;           /* how easily fire reaches it and eats it */
  uint8_t rate;                     /* ticks between its updates, when it asks for them */
  uint8_t of, push;                 /* its material, and what a piston does to it */
  bool known, ticks, tells, opaque, whole; /* ticks: updated at random; tells: a new value of its data reaches the clients; whole: a full cube */
} block;

typedef struct { block of[256]; material made[OF_PISTON + 1]; } block_table; /* by block, and by what it is made of */
const block_table *blocks(void);
#endif
