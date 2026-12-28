# Fox Hollow

A calm pixel-art civilisation builder for SnowFoxOS, in the spirit of Anno and
Unknown Horizons - with foxes, in an open world of mountains and valleys.

- Explore a large generated world with mountains and rivers, claim land,
  build production chains
- Isometric view you can turn in 90 degree steps, cosy fox dens with smoking chimneys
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
| Turn view | R-stick / Select | F / G  | ; / ' (Ö / Ä on German) |    |
| Pause     | Start        | Esc        | Esc        |            |

Game speed (1x to 3x) is in the pause menu.

## View

The valley is drawn isometrically. The cursor follows the grid: up moves to the
upper right, right to the lower right. Every player can turn their own view.

## Roads and market

Road tiles melt into one surface: two roads side by side become a broad street,
a block of tiles becomes a paved square.

Every building needs a road to the Great Den or a Store Hollow. Choose *Road*,
hold the build button where it starts, move to where it ends and let go.
Cancel drops the line. Over a river the road becomes a wooden bridge.

Connect a *Market* (3x3 tiles), switch to look mode, point at it and press build. Set for
each good how much to keep; the rest is sold automatically.

## Worlds from before 0.5

Old saves still load, but they have no rivers and part of the mountains is now
meadow. Start a new hollow to get the new landscape.

## Prices and growth

Every further building of the same kind costs more than the one before, so plan
what you really need. The price is shown while you choose.

Burrows and workshops that are fed, staffed and connected for a few minutes turn
*cosy*, and later *grand* - with flower beds, a fence, a paved terrace and
pennants. They pay for it from spare wood and stone (grand ones also want
blankets or juice) and then earn or produce more. Look at one to see what is
still missing.

## Production chains

    forest -> Woodcutter -> wood          mountain -> Stone Digger -> stone
    Berry Farm (3x3) -> food              meadow -> Mousing Lodge -> food
    thistles -> Fluff Picker -> fluff -> Weaver -> blankets
    herbs -> Herbalist -> remedy          food -> Berry Press -> juice
    crystals -> Crystal Dig -> crystal + wood -> Lantern Maker -> lanterns

## License

GPL-3.0, see `LICENSE`. No third-party graphics, samples or fonts.
