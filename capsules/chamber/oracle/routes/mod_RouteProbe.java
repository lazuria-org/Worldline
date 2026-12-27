import buildcraft.api.EntityPassiveItem;
import buildcraft.api.Orientations;
import buildcraft.transport.TilePipe;
import net.minecraft.block.Block;
import net.minecraft.block.entity.BlockEntity;
import net.minecraft.client.Minecraft;
import net.minecraft.entity.ItemEntity;
import net.minecraft.inventory.Inventory;
import net.minecraft.item.ItemStack;
import net.minecraft.world.World;

/** One unit enters a real BuildCraft line. Never write a destination slot. */
public final class mod_RouteProbe extends BaseMod {
    private static final int ORE = 15, READY = 20, WINDOW = 240;
    private static final String[] FACES = {"west", "east", "down", "up", "north", "south"};
    private static final Orientations[] IN = {Orientations.XPos, Orientations.XNeg,
        Orientations.YPos, Orientations.YNeg, Orientations.ZPos, Orientations.ZNeg};
    private static final int[][] STEP = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
    private final int[] first = new int[12];
    private final int[] offered = new int[12];
    private long start;
    private int callbacks;
    private long injected;
    private long previous;
    private int warmup;
    private boolean started;
    private int x, z, pipe, machine;

    public static mod_RouteProbe active;
    public mod_RouteProbe() {
        active = this;
        if (!Boolean.getBoolean("route.solo")) ModLoader.SetInGameHook(this, true, true);
    }
    public String Version() { return "1"; }

    private static int block(String type) {
        for (int i = 0; i < Block.BY_ID.length; i++) {
            if (Block.BY_ID[i] != null && Block.BY_ID[i].getClass().getName().equals(type)) return i;
        }
        throw new IllegalStateException("missing " + type);
    }

    private int count(Inventory inv, int limit) {
        int n = 0;
        for (int slot = 0; slot < limit; slot++) {
            ItemStack s = inv.getItem(slot);
            if (s != null) {
                if (s.id != ORE || s.getMetadata() != 0) throw new IllegalStateException("foreign stack");
                n += s.size;
            }
        }
        return n;
    }

    private void observe(World w, int i, int tick) {
        int face = i % 6;
        int[] step = STEP[face];
        int dx = step[0], dy = step[1], dz = step[2];
        int tx = x + 8 * (i % 4), ty = 108, tz = z + 8 * (i / 4);
        int ax = tx - dx * 2, ay = ty - dy * 2, az = tz - dz * 2;
        boolean control = i < 6;
        if (tick == 4) {
            // Prepare the arena after startup callbacks and before injecting any item.
            for (int cx = (tx - 3) >> 4; cx <= (tx + 3) >> 4; cx++)
                for (int cz = (tz - 3) >> 4; cz <= (tz + 3) >> 4; cz++)
                    w.getChunkSource().loadChunk(cx, cz);
            if (!w.isChunkLoaded(tx, ty, tz)) throw new IllegalStateException("arena chunk unavailable " + i);
            for (int u=-3; u<=3; u++) for (int v=-3; v<=3; v++) {
                w.setBlock(tx+u,ty-4,tz+v,1);
                if (Math.abs(u)==3 || Math.abs(v)==3)
                    for (int h=-3; h<=2; h++) w.setBlock(tx+u,ty+h,tz+v,1);
            }
            for (int k = -1; k < 3; k++) w.setBlock(tx - k*dx, ty - k*dy, tz - k*dz, 0);
            w.setBlockWithMetadata(tx, ty, tz, control ? 54 : machine, control ? 0 : 3);
            w.setBlock(tx - dx, ty - dy, tz - dz, pipe);
            w.setBlock(ax, ay, az, pipe);
            if (w.getBlock(tx, ty, tz) != (control ? 54 : machine))
                throw new IllegalStateException("arena placement failed " + i);
        }
        if (tick < READY) return;
        TilePipe a = (TilePipe) w.getBlockEntity(ax, ay, az);
        TilePipe b = (TilePipe) w.getBlockEntity(tx - dx, ty - dy, tz - dz);
        BlockEntity target = w.getBlockEntity(tx, ty, tz);
        if (w.getBlock(tx, ty, tz) != (control ? 54 : machine) ||
            (!control && !target.getClass().getName().equals("ic2.TileEntityMacerator")))
            throw new IllegalStateException("unexpected destination " + i + " at " + tick + " got " + w.getBlock(tx,ty,tz) + " " + target);
        Inventory inv = (Inventory)target;
        if (tick == READY) {
            if (count(inv, inv.getSize()) != 0 || a.getNumberOfItems() != 0 || b.getNumberOfItems() != 0)
                throw new IllegalStateException("route not empty");
            EntityPassiveItem p = new EntityPassiveItem(w, ax+.5, ay+.25, az+.5, new ItemStack(ORE, 1, 0));
            a.entityEntering(p, IN[face]);
            offered[i] = a.getNumberOfItems();
        }
        int stored = count(inv, control ? inv.getSize() : 1);
        if (stored > 0 && first[i] == 0) first[i] = tick - READY;
        if (tick == READY + WINDOW) {
            int ground = 0;
            for (Object o : w.entities) if (o instanceof ItemEntity) {
                ItemEntity e = (ItemEntity)o;
                if (Math.abs(e.x-tx-.5)<3.9 && Math.abs(e.y-ty)<4 && Math.abs(e.z-tz-.5)<3.9 &&
                    e.item.id == ORE && e.item.getMetadata() == 0) ground += e.item.size;
            }
            System.out.println("ROUTE row " + (control ? "chest" : "macerator") + " " + FACES[face] +
                " " + offered[i] + " " + stored + " " + (count(inv, inv.getSize()) - stored) + " " +
                (a.getNumberOfItems() + b.getNumberOfItems()) + " " + ground + " " + first[i]);
        }
    }

    public boolean OnTickInGame(Minecraft mc) { return step(mc.world); }

    public boolean step(World w) {
        try {
            if (w == null || warmup++ < 60) return true;
            if (!started) {
                x = -56;
                z = 25;
                start = w.getTime();
                pipe = block("buildcraft.transport.BlockCobblestonePipe");
                machine = block("ic2.BlockMachine");
                System.out.println("ROUTE start " + w.getSeed()+" "+x+" "+z+" "+pipe+" "+machine);
                started = true;
            }
            int elapsed = callbacks++;
            // A host can tick its world more than once between callbacks.
            // Keep the original setup cadence, then measure from actual injection.
            if (elapsed == READY) {
                injected = previous = w.getTime();
            } else if (elapsed > READY) {
                long now = w.getTime();
                if (now < previous || now - injected > WINDOW)
                    throw new IllegalStateException("missing exact observation tick");
                if (now == previous) return true;
                previous = now;
                elapsed = READY + (int)(now - injected);
            }
            if (elapsed == 4 || elapsed == READY || elapsed == READY + WINDOW)
                System.out.println("ROUTE clock " + elapsed + " " + (w.getTime() - start));
            for (int i = 0; i < 12; i++) observe(w, i, elapsed);
            if (elapsed == READY + WINDOW) {
                System.out.println("ROUTE done");
                return false;
            }
            return true;
        } catch (Throwable t) {
            t.printStackTrace();
            System.out.println("ROUTE error");
            return false;
        }
    }
}
