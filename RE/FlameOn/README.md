The challenge can be distributed via the ctf.bps file on it's own.

To verify the challenge, Two tools will be needed:
	Floating IPS (https://www.romhacking.net/utilities/1040/): This is used to install the bps patch file onto a "legally acquired rom" of Super Mario World for the SNES
	Bizhawk (https://github.com/TASEmulators/BizHawk/releases/tag/2.11.1): This is the emulator with dev tools that you'll need to read the flag out from RAM
	
To install the patch: Enter the floating folder, the only relevant file here is flips.exe. Within flips, click "Apply Patch". The first thing it will ask for is the patch file (ctf.bps).
The next thing it will ask for is the ROM file, this is the unmodified NTSC (us/international version) copy of SMW. Lastly it will ask what to save the final rom as, this is the one we will load into bizhawk.

To run the solve.tasproj file in Bizhawk, first open Emuhawk.exe, then in the top left navigate to File>Open ROM, and select your patched SMW rom.
Next, locate the Tools tab at the top of Bizhawk, the two relevant tools to us are the Hex Editor and TAStudio, open both.
In TAStudio, navigate to File>Open and select solve.tasproj, it will jump straight to the last frame of the replay. If you wish to watch the whole replay, you can always hit the "<<" button, and then press the play button ("< ||")

Next, navigate to the Hex Editor, and scroll down to 00C100, on the right side, in the data, you should see the flag. This can be left clicked and dragged to copy the corresponding hex on the left side of the hex editor,
then simply run through a hex to ascii converter to get a copyable plain text flag.