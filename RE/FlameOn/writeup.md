To solve the challenge, These tools will be needed:
	Floating IPS (https://www.romhacking.net/utilities/1040/): This is used to install the bps patch file onto a "legally acquired rom" of Super Mario World for the SNES
	Bizhawk (https://github.com/TASEmulators/BizHawk/releases/tag/2.11.1): This is the emulator with dev tools that you'll need to read the flag out from RAM
	HxD (https://mh-nexus.de/en/hxd/): This is a hex editor that we will use to find memory values to look at via comparison between the original rom and the patched one.
	SMWDisX (https://github.com/IsoFrieze/SMWDisX): This is one of two disassemblies of Super Mario World, and the one that was used 
	
To install the patch: Enter the floating folder, the only relevant file here is flips.exe. Within flips, click "Apply Patch". The first thing it will ask for is the patch file (ctf.bps).
The next thing it will ask for is the ROM file, this is the unmodified NTSC (us/international version) copy of SMW. Lastly it will ask what to save the final rom as, this is the one we will load into bizhawk.

Our first order of business is to figure out what has changed with the patch, we could probably just do it with HxD and an online SNES Ram map, but using the disassembly on github lets us fast track certain things.
For one, we can find out if this rom is a LoROM or a HiROM configuration by just looking at the disassembly, as in smw.asm (the main asm file that tells the compiler exactly what order and which banks are necessary), its the literal second line of actual code, which reads "lorom".
The other way we could find this information out is via cross referencing the rom with nocash's snes specs (https://problemkaputt.de/fullsnes.htm). Find "SNES Cartridges > SNES Cartridge ROM Header". The written offsets are noticeably different for ROMs vs actual cartridges, 
as the website states:"In ROM-images it is found at offset 007Fxxh (LoROM), 00FFxxh (HiROM), or 40FFxxh (ExHiROM)" How do we go about finding the header then? We can check each offset beginning with the LoROM offset and seeing if the header is there. If in the data, we can see the game's
title in plain text, then we've located the header.

![Hey look it was at the LoROM offset](writeupImages/header.png)

We can additionally verify this completely by looking at the offset 7FD5, searching the page for "map mode" where the cartridge header states "see below" brings up to the "Rom Speed and Map Mode" section, where we can see that Mode 20 = LoROM.
We've gone through all this effort to verify the Rom's mapping because this affects the memory offsets, so having the wrong mapping is going to translate into the wrong addresses in bizhawk.
In the same vein, we also need to check if the rom has a header. If the rom has a header, it will be exactly 512 kb larger than the nearest mb. Unheadered roms therefore, can be verified by looking at the filesize in bytes and running a modulus operation on it.
If the filesize mod 1024 = 0, there is no header. If the filesize mod 1024 = 512, there is a header. If the filesize mod 1024 doesnt equal either of these, the rom will probably not load period. If there is a header, we will have to account for that in our address translation too.
The rom that I'm using did not come out to having a header, so we can ignore this for now.

Searching "how to calculate lorom offset" brings us this webpage: https://wiki.superfamicom.org/asm-hacking-for-dummies, which lays out simple formulas for calculating the offset. Dividing the offset by 8000 (in hex) gives us the bank number, and running the offset mod 8000 (also in hex)
gives us 4 digits, which are the offset within the bank.

We can validate this by checking the first difference by using HxD, Find "Analysis > Data Comparison > Compare" and set one data source to the unmodified rom, and the other to the patched rom. The first offset that has a difference is 01C3. 1C3 / 8000 = 0, this is in Bank 0, 1C3 % 8000 = 1C3. 
We add 8000 to accomodate for the RAM instructions in the first half of the bank, so our address to look for in bizhawk is 81C3. Opening the modified rom in Bizhawk and going to Tools > Debugger, we can see that address 81C3 has an instruction of "JSR 108000" The next few differences are continuations of this same modified section.
The next difference we see has an offset of 07D7, which if you'll remember earlier, is part of the header. This bit corresponds to the rom size, which makes sense as the modified rom is expanded.
The first worthwhile difference we see after this is at address C5F9 in HxD, which converts to bank 1, address C5F9.
This is the last difference we see with direct byte comparisons, but we do also see that in the patched rom, there is some other data beginning at offset 80000, this must be an extra bank that the patch added.

Stepping into that "JSR 10800" gives us the instructions in the new bank that got added.

![Decompiled instructions](writeupImages/debugger.png)

Of importance here are the "LDA 0DBF" followed by "CMP 050" (ignore the D in front) and the "LDA 13BF" followed by "CMP 02A" Using a publicly available SMW memory map (https://www.smwcentral.net/?p=memorymap&game=smw&region=ram), we can quickly check that
ODBF is the player's coin count, and 13BF is the translevel number. and these can be quickly verified by setting ram watches in bizhawk and playing a little bit. You'll see 0DBF change with the coin count and 13BF change with the level. 50 in hex is 80 decimal, and 2A in decimal is 42. Notice that Yoshi's island 1 has a translevel
number of 41 and yoshi's island 2 has a translevel number of 42, which matches the comparison, so we need a coin count of 80 on yoshi's island 2. How do we trigger this though? There must be a missing component somewhere. Recall the instruction in bank 1 that we never got around to checking?

Using the "jump to PC" in the debugger, we can see this instruction (1C5F9) reads "JSR 108036" followed immediately by a padded bit. We know this is in bank 1, and there seems to be a complete instruction after this.

![More decompiled instructions](writeupImages/figuringoutFire.png)

Recall the hint in the challenge description that the "fire flower acts strangely", Searching for "Fire" in Bank_01, returns 41 results. However, the GiveMarioFire function is immediately followed by "GiveMario1Up", which looks suspiciously familiar to the second function we see in the debugger. We can assume then, that this jump happens
at the end of the fire flower function.

So the fire flower function triggers the check for 80 coins and yoshi's island 2. Succeeding this check presumably writes the flag somewhere, probably into ram, but how do we find it? Go back to the hex editor, set the domain back to WRAM (This is what it is by default), and do "File > Save as Text", This outputs the hex dump to a txt file.
We know that the flag must start with "sun{", so convert this to hex (73 75 6e 7b), and search the file for it, you'll find a section of hex "73 75 6E 7B 46 31 61 4D 33 5F 6F 4E 5F 4D 34 72 31 30 7D", followed by padding, which converts to our flag.