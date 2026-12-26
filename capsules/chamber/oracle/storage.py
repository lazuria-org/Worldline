"""Persistence scope is one server tile, independent of the lockstep menu tests."""
from tempfile import TemporaryDirectory
import subprocess as sp
from pathlib import Path
from moments import HERE
from twins import Twins, digest

def persistence():
    twins = Twins()
    original = (HERE/'ChestSave.java').read_text()
    mapped = 'package net.minecraft.src;\n'+original
    for old,new in [('gk','TileEntityChest'),('iq ','NBTTagCompound '),('new iq()', 'new NBTTagCompound()'),
                    ('fy ', 'ItemStack '),('new fy(', 'new ItemStack('),('chest.a(0,', 'chest.setInventorySlotContents(0,'),
                    ('chest.a(26,','chest.setInventorySlotContents(26,'),('chest.a()', 'chest.getSizeInventory()'),
                    ('chest.b(tag)','chest.writeToNBT(tag)'),('chest.a(tag)','chest.readFromNBT(tag)'),
                    ('chest.d_(', 'chest.getStackInSlot('),('item.c ','item.itemID '),('item.a)', 'item.stackSize)'),
                    ('tag.a(out)', 'tag.writeTagContents(out)'),('tag.a(in)', 'tag.readTagContents(in)')]:
        mapped = mapped.replace(old,new)
    with TemporaryDirectory(dir='/dev/shm') as tmp:
        folder = Path(tmp)
        runs = []
        for side,src,cp,main in [
            ('official',original,twins.root/'local/workspaces/b1.7.3/jars/minecraft_server.jar','ChestSave'),
            ('mapped',mapped,twins.driver/'mapped-r8','net.minecraft.src.ChestSave')]:
            dest = folder/side
            dest.mkdir()
            f = dest/'ChestSave.java'
            f.write_text(src)
            sp.run([twins.java.parent/'javac','-proc:none','-cp',cp,'-d',dest,f],check=True,timeout=30)
            runs.append([twins.java,'-cp',f'{dest}:{cp}',main])
        answers = []
        for writer in runs:
            data = folder/'tile.nbt'
            sp.run(writer+['save',data],check=True,timeout=20,cwd=folder)
            for reader in runs:
                answers.append(sp.check_output(reader+['load',data],timeout=20,cwd=folder,text=True).splitlines())
            data.unlink()
    ok = all(rows==['0 4 5','26 4 1'] for rows in answers)
    return {'scope':'chest NBT between fresh JVMs, slot, id and count','results':answers,
            'identity':twins.identity, 'adapter':digest((original+mapped).encode())},0 if ok else 1
