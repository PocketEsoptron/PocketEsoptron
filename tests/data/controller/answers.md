# presses.txt

A real controller (Xbox layout), read through XInput every 4 ms with the game's map open. Each line is
the time in ms and the buttons down from then on, in XInput's bits: 0001 D-pad Up, 0010 Menu,
0020 View, 0100 LB, 0200 RB. A line is written only when the buttons change.

What was done, in order, with a pause of a few seconds between each:

1. View, then Menu 25 ms later, both held 1.5 s: the menu opens (one Hold).
2. View and Menu tapped together, let go after 0.1 s: nothing.
3. Menu tapped alone, View tapped alone, then both held 0.9 s: Menu, View, then one Hold.
4. LB tapped 3 times, RB tapped 3 times: three LB presses, three RB presses, no repeats.
5. RB held 2.6 s, LB held 2.3 s, LB held 2.4 s: a press each, then a repeat every 80 ms from 400 ms on.
6. View held, LB tapped twice, RB tapped twice, View let go: four presses with View, no View press.
7. View tapped alone: View.
8. D-pad Up tapped: Up.
9. Menu, then View 0.4 s later, both held 1.3 s: one Hold.

# menu-presses.txt

The same controller and the same way of writing, Menu used as the shift key. A pause of a few
seconds between each:

1. Menu held, LB tapped twice, Menu let go: two LB presses with Menu, no Menu press.
2. Menu held, RB tapped twice, Menu let go: two RB presses with Menu, no Menu press.
3. Menu held, D-pad Up tapped, Menu let go: Up with Menu, no Menu press.
4. Menu tapped alone: Menu.
5. View tapped alone, 1.5 s after the Menu tap: View.

# minimap.png

The top left 400x300 of the game at 1920x1080, out in the world while a controller is used. The
game draws the minimap smaller there: its square is at 121.5, 49.5, 174 across. The minimap shows,
the square the keyboard uses doesn't have it.
