# VT-Alt

VT-Alt is an experimental downstream of 9front `vt`.  It keeps the stock
terminal behavior by default and provides opt-in keyboard experiments for
applications that need modifier-key events inside a Rio window.

The initial source import is `sys/src/cmd/vt` from 9front release 11554,
commit `2191d72205863d2c53ea6ac36991cb4c13204c7c`.

## Build

On 9front:

```
mk
```

This produces the `vt-alt` command.  `mk install` installs it in the normal
architecture-specific binary directory without replacing stock `vt`.

## Alt-as-Meta mode

Run VT-Alt with `-m` to treat left Alt as a terminal Meta modifier:

```
vt-alt -m lg main.lg
```

In this mode VT-Alt opens the current Rio window's `/dev/kbd`, tracks key
state, and sends an Escape prefix before a key pressed with left Alt.  Thus
Alt-X is delivered to the terminal application as Escape followed by `x`.
The mode is per process and therefore per Rio window.

Use ordinary Drawterm when testing this mode.  Drawterm's own `-m` mode must
be left off so that the left-Alt key event reaches Plan 9.

Without `-m`, VT-Alt uses `/dev/cons` exactly as stock `vt` does and retains
Plan 9 Compose behavior.

The raw-key decoder is currently experimental.  It covers ordinary US-ASCII,
Control keys, Caps Lock, terminal navigation/function keys, and key repeat.
Compose and AltGr input are not available while `-m` is active.  Additional
keyboard layouts will require layout-aware translation.

## Backspace-as-DEL mode

Add `-d` to make the physical Backspace key send ASCII DEL (`0x7f`) to a
terminal application in raw mode:

```
vt-alt -md lg main.lg
```

This is useful for Emacs-style applications that bind DEL to backward delete
while retaining `C-h` as a distinct command.  VT-Alt distinguishes the
physical Backspace key from Ctrl-H through `/dev/kbd`: Backspace becomes DEL,
Ctrl-H remains byte `0x08`, and the physical Delete key retains its normal
terminal escape sequence.  Cooked-mode editing remains unchanged.

`-d` requires `-m`, because `/dev/cons` exposes both physical Backspace and
Ctrl-H as the same byte and cannot preserve that distinction.

## Extended colors

VT-Alt renders xterm extended-color SGR sequences, including 24-bit RGB
foregrounds and backgrounds (`38;2;r;g;b` and `48;2;r;g;b`) and 256-color
indexes (`38;5;n` and `48;5;n`). Classic ANSI colors continue to use VT's
existing palette.

Extended colors do not require an option: programs explicitly request them in
their terminal output. Use `-b` when the program expects a dark default
background:

```
vt-alt -bmd lg main.lg
```

## Default foreground

Use `-F rrggbb` to replace the terminal's default foreground with an RGB
color. This affects text that does not request its own ANSI color; explicit
classic, 256-color, and true-color output is unchanged. For example, a softer
foreground on the `-b` dark background is:

```
vt-alt -bmd -F bfc3cc lg main.lg
```

An optional leading `#` is accepted when the value is quoted from the shell.

## License

VT-Alt retains 9front's MIT license; see `LICENSE`.
