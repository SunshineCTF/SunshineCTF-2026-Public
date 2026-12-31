# Writeup

Follow the layout from the grave key to the sun, writing down the letters as you go.

1. Open `boardwriter.klc` in a text editor. In the `LAYOUT` section, find the only entry ending in `@`: `0060@`. This points to the starting section, `DEADKEY 0060`.

2. It contains this line:

   ```text
   0073  02d0@
   ```

   The left value is the Unicode code for the character to type: `0073` means `s`. Write down `s`. The right value tells you where to go next: `02d0@` means find `DEADKEY 02d0`.

3. In that section, follow:

   ```text
   0075  02ed@
   ```

   `0075` means `u`. Write down `u`, then go to `DEADKEY 02ed`. Its next letter is `n`. You now have `sun`.

4. Keep following the links and collecting letters. Each section has one line: decode the character on the left, then follow the section number on the right. Use a Unicode lookup to convert the codes.

5. The successful route ends with:

   ```text
   007d  2600
   ```

   `007d` means `}`. Write it down and stop: the keyboard has reached the sun.

The letters you collected are already in the correct order:

```text
sun{praisethesun}
```
