# Draw through a minimal model of the Atari's display

The port draws the picture from the four interleaved bitplanes at the screen address, with the 16 colours of the palette, in 320×200. Translated routines keep writing screen memory as the original does, so pixel-exact output follows without re-deriving each draw routine at a higher level.

The game changes colours in the middle of the picture, from its Timer B handler. So the model keeps each line's bitplanes and palette as they are when the line has been shown, and composes the picture once per frame from those. That's 38 KB a frame. Keeping only the palette and reading the bitplanes at the end of the frame was tried, and differs from Hatari in a frame where the game draws into the screen that's being shown. Colours are the STE's, with 4 bits per channel, in the STE's bit order.

It isn't a machine emulator. A colour changes between two lines, never inside one, and the blitter, the STE's scrolling and its sample sound aren't there, because the game doesn't use them. Hatari's screenshots check it: 1,823 of them, from the attract mode and a two-player game, are the same to the pixel (bootstrap ticket 07).
