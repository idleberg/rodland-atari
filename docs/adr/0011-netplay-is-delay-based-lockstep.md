# Netplay is delay-based lockstep, without rollback

In a network game, both machines run the whole game and only send each other their inputs, one for each frame. That works because the game's state depends on nothing but the disk image and the inputs: the clock is the port's own (ADR 0008), a load takes as long as that says, and nothing of the machine that it runs on gets into the emulated memory. A replay of an input log shows the same.

An input is played a fixed number of frames after it was read, on both machines. That's the input delay, and it gives the input time to arrive. If it isn't there in time, the game waits. The netplay host is player 1 and the joiner player 2. The shell does all of it, in place of reading the joysticks itself, and the translated game doesn't know of it. So parity (ADR 0001) isn't touched.

This is the Amiga port's design (its ADR 0017), and most of the code is from there. One thing is simpler here. The Amiga port's loads run many frames in one step, so it counts steps. Here the shell gets every frame, loads included (ADR 0010), so lockstep counts the game's own frames, and the two machines and their input logs have the same numbers.

**We don't do rollback**, where a machine guesses the other one's inputs and goes back if it was wrong. We don't let anybody join a game that's going on, and we don't get two games back together once they've parted. All of these need a saved state, and the tasks are native coroutines (ADR 0006), whose stacks can't be saved. Parity does copy them back (ADR 0006), but only within one process, and at the same address.

**The netplay host picks the delay**, and it stays for the whole game. It measures round trips for 2 seconds and takes half the 95th percentile, and a frame more, but at least 2 frames. `--delay` sets it by hand. For two players side by side in a platform game, a delay of a few frames doesn't hurt. If the connection gets worse during the game, it just waits more often.

**Both games have to start with the same memory.** So the two compare a hash of the packs before they play, over whole sectors, because the game loads those into its memory, with what's left over after a pack. They don't compare the files, which can differ where it makes no difference. The high scores aren't part of the packs, and every player has their own, so the joiner gets the netplay host's.

**Both hash their memory every 50 frames**, and the hash goes along with the inputs. If the two differ, the games have parted. That would be a bug, and it can't be mended during the game, so it stops for both and names the frame.

**The version of netplay goes up with any change that makes two builds play the same inputs differently**, and not only when the messages change. That includes a change to what the port's clock charges. Two versions that don't match are turned away before the game, and otherwise they would part in the middle of it.
