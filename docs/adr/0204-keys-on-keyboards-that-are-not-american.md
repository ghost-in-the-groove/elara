# 0204. Keys on keyboards that are not American

- Status: Accepted
- Date: 2026-11-29

## Context

The keys by default and the keys a player chooses (ADR-0202) were written
for an American keyboard. Three kinds of keyboard behave otherwise where it
matters:

- On a French (AZERTY) keyboard the digits need Shift: the key of 1 types
  "&", and Shift with it types "1".
- On German (QWERTZ), Spanish and French keyboards AltGr types the
  characters printed on the side of the keys ("}" with the key of 0 in
  German, "€" with E, "@" with 2 in Spanish). Windows takes AltGr for Ctrl
  and Alt together, so a shortcut with Ctrl, Alt and a character takes that
  character from the score and from every text field: with Ctrl+Alt+0 for
  "spaced as the others", a German player could not type "}" in a lyric.
- Signs that need Shift ("+" on an American keyboard, any digit on AZERTY)
  arrive in a key event with Shift held. Qt matches a shortcut without the
  Shift it took to type the sign, so Ctrl, Shift and = runs Ctrl++, and
  Ctrl, Shift and the key of 1 on AZERTY runs Ctrl+1. The Keys dialog kept
  the Shift, and such keys could never be pressed again.

The keys the tests can press are the keys Qt is given, not a layout's: CI
has no French or German keyboard. What a layout types is fixed by its
standard, so the rules can be checked against it in tests.

## Decision

- A key with Ctrl, Alt and a character (a letter, a digit or a sign) cannot
  be given to a command: the dialog says it is AltGr on many keyboards.
  "Spaced as the others" moves from Ctrl+Alt+0 to Ctrl+Alt+Home; no other
  default key had Ctrl, Alt and a character. Keys with Ctrl and Alt and an
  arrow, a function key or Home stay allowed.
- A key caught by the dialog drops the Shift a digit or a sign took to type
  (`KeyMap::portable()`), as Qt matches it: Ctrl, Shift and = is Ctrl++;
  Ctrl, Shift and the key of 1 on AZERTY is Ctrl+1. A letter keeps its
  Shift (Ctrl+Shift+S), and so do keys that type nothing (Shift+F5).
- The keys by default stand as they are on the three layouts:
  - every sign they use is typed without AltGr: "+" and "=" with Shift or
    without, "-" without, "0" without (with Shift on AZERTY, which Qt matches
    as the key without Shift);
  - the score's own keys read the key Qt reports, so on AZERTY the digits
    are typed with Shift, as there in every program: a fret, Ctrl and a digit
    for a tuplet, Alt and a digit for a voice. The keys of the effects are
    the characters they type ("'" staccato, "_" tenuto, '"' staccatissimo),
    so on AZERTY the keys of 4, 8 and 3 without Shift put those marks.

## Consequences

- `tests/app/test_key_map.cpp` checks that no key by default is AltGr, that
  AltGr keys are refused and that a shifted digit or sign is kept as Qt
  matches it.
- A key chosen on one keyboard is kept as portable text and means the same
  character on another; on a keyboard where that character needs Shift, Qt
  still matches it.
- A player with a layout not checked here (Nordic, Czech, Turkish...) gets
  the same rules: no AltGr key by default, signs kept as Qt matches them.
