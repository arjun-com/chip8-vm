# CHIP-8 Emulator

A CHIP-8 emulator written in C.

## What is CHIP-8?

CHIP-8 is a simple, old virtual machine from the 1970s. Programs written for it are tiny — just a few kilobytes — and the instruction set has only 35 opcodes. That simplicity makes it the classic starting point for learning how emulators work.

## Why build one?

Building a CHIP-8 emulator teaches you the fundamentals that apply to every emulator ever made:

- **Fetch / decode / execute** — how a CPU processes instructions one step at a time
- **Memory layout** — how a program sits in memory and how the CPU addresses it
- **Registers and the stack** — what they are and why they exist
- **Timers and display** — how hardware ticks independently of the CPU

Once you understand CHIP-8, the jump to emulating a Game Boy, NES, or any other system is a matter of scale, not new concepts.

## Building

```
make
```

## Running a ROM

```
./chip8 path/to/rom.ch8
```
