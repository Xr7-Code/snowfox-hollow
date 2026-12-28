# Fox Hollow

A calm pixel-art civilisation builder for SnowFoxOS, in the spirit of Anno and
Unknown Horizons - with foxes, in an open world of mountains and valleys.

- Explore a large generated world, claim land, build production chains
- Roads with fox carriers: nothing is delivered without a road
- A market where you sell surplus goods for shinies
- Small pixel graphics painted by code, ASCII-style intro and menus
- Three kinds of foxes: Wanderers, Settlers and Elders
- Seasons, day and night, goals up to the Great Howl
- 1 to 4 players building one hollow together, split screen
- Controller, keyboard and mouse
- Original music and sounds, generated at run time
- Written in C with SDL2, autosaves

## Install

    sudo snowfox stash install snowfox-hollow
    snowfox hollow

Without SnowFoxOS (Debian): `sudo ./install.sh`

## Controls

| Action    | Controller   | Keyboard 1 | Keyboard 2 | Mouse (P1) |
|-----------|--------------|------------|------------|------------|
| Cursor    | stick/d-pad  | WASD       | arrows     | move       |
| Build     | A            | Space      | R-Ctrl     | left       |
| Choose    | LB / RB      | Q / E      | , / .      | wheel      |
| Look mode | B            | C          | - (/ on US)| right      |
| Remove    | X            | X          | R-Shift    | middle     |
| Go home   | Y            | R          | Backspace  |            |
| Pause     | Start        | Esc        | Esc        |            |

Game speed (1x to 3x) is in the pause menu.

## View

The valley is drawn isometrically. Up moves the cursor along the grid to the
upper right, right to the lower right.

## Roads and market

Road tiles melt into one surface: two roads side by side become a broad street,
a block of tiles becomes a paved square.

Every building needs a road to the Great Den or a Store Hollow. Choose *Road*
and hold the build button while moving to draw it.

Connect a *Market* (3x3 tiles), switch to look mode, point at it and press build. Set for
each good how much to keep; the rest is sold automatically.

## Production chains

    forest -> Woodcutter -> wood          rocks -> Stone Digger -> stone
    bushes -> Berry Gatherer -> food      meadow -> Mousing Lodge -> food
    thistles -> Fluff Picker -> fluff -> Weaver -> blankets
    herbs -> Herbalist -> remedy          food -> Berry Press -> juice
    crystals -> Crystal Dig -> crystal + wood -> Lantern Maker -> lanterns

## License

GPL-3.0, see `LICENSE`. No third-party graphics, samples or fonts.
