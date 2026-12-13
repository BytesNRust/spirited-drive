# Tracks from Action Ware 6

*Action Ware 6* (1996) is a shareware collection that holds tracks people made for *The Need for Speed*. Spirited Drive Studio can import them into the game. None of them comes with Spirited Drive: you need your own copy of the collection (a folder with `tracks1` and `tracks2`) and your own copy of the CD, because an imported track takes its pictures and settings from the CD track it was made over.

## Import, drive, keep

1. In Studio, **Settings > Sources**: choose the **TNFS CD** folder and the **AW6** folder. Studio says how many tracks it found.
2. **Import...** on the main menu: tick the tracks and press **Import**. Each becomes a project under **My projects**, with **Imported** as its origin.
3. Open a project to see its card. **Drive** races it, **Install** puts it in the game, where added tracks load in Restomod only.

You can change a track's name, description and times of day; its road, its author and its light are kept as the author left them ([track-editor.md](../track-editor.md)).

**Deliver > Zip** makes a zip that holds no file of the CD: the player who installs it needs their own CD ([what the Studio's zips hold](mod-format.md#what-the-studios-zips-hold)). The card, the picture and the track's README go in it whole, so ask the author before you share someone else's track.

## Ten tracks to start with

These have a named author, scenery of their own, a road that closes, and have been driven to the finish by the game's autopilot with a full field. Many tracks of the collection have no scenery at all.

| Title | Author | Folder | Made over | What it is |
|---|---|---|---|---|
| The Rusty Springs Figure 8 | Joe McGinn | `tracks1/t30` | TR1 | circuit |
| Autumn Valley Twister | Chris Cavin | `tracks2/autmvly1` | TR2 | circuit |
| City 2 | Scott Ford | `tracks2/city2` | CY1 to CY3 | three stages |
| Coaster (replaces City segment 1) | Squeege | `tracks2/coaster` | CY1 | first stage; the other two are the CD's |
| Drop, Peak and Vert (City tracks) | The Terrible Twinz (Jonno + CJ) | `tracks2/coolcity` | CY1 to CY3 | three stages |
| Eccentricity II | Geoffrey V. Brown | `tracks2/eccentr2` | TR5 | circuit |
| FenderBender (Lost Vegas replacement) | Dean Barry | `tracks2/fenderb` | TR4 | circuit |
| Mountain Madness | Neil 'Jed' Jedrzejewski | `tracks2/mountain` | TR3 | circuit |
| Rocky Mountain High | Chris Cavin | `tracks2/vertigo2` | TR3 | circuit |
| Vertigo Ridge (modified) | Geoffrey V. Brown | `tracks1/t03` | TR3 | circuit |

Several entries of the collection are the same track in another folder: tick one of them.

## An edition for them

Added tracks each have their own row and Best Times. To race them as one set, make an [edition](../modding.md#editions) once they are installed: in Spirited Drive Manager, **Editions**, **New** (it starts as the standard edition), then **Rename...** it and, on the **Tracks** tab, switch on the added ones you want and off the rest. Or write `editions/action-ware.ini` in your player folder:

    name=Action Ware
    cars=rx7,nsx,supra,911,zr1,viper,512tr,diablo
    tracks=the-rusty-springs-figure-8,autumn-valley-twister,city-2,coaster-replaces-city-segment,drop-peak-and-vert-city-track,eccentricity-ii,fenderbender-lost-vegas-repla,mountain-madness,rocky-mountain-high,vertigo-ridge-modified

and choose it in the game with Game Mode's selector. The ids are the ones Studio gives the first import of each track; a second import of the same title ends in `-2`.
