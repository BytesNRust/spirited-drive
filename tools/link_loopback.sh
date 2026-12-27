#!/usr/bin/env bash
# A link race on one machine: two or more tnfs instances (the host on UDP 15000, the clients on 15001..), each with
# its own --user scratch directory and the SDL dummy drivers, driven by input scripts through the network menus into
# a race on the network game's default track (Coastal, segmented), the humans driven by TNFS_AUTOPILOT=1 (a test
# harness only). Then, by MODE:
#   finish    both machines reach the race's end ("race over" in both logs)
#   continue  Done on the results and Continue at the Checkpoint: both race segment 2 to its end
#   quit      Done, Quit game and Yes (the Y key) at the Checkpoint, then Exit at Game Mode: every machine exits by itself
#   quitclick the same with Yes clicked (the mouse)
#   refused   with HOST_ENV="TNFS_FAKE_HOST_TRACK=N" (a track word past the nine): every client leaves the game before the race,
#             its banner saying the host's track is not in this version; nobody races
#   stay      before the race one machine (ASKER=client, the default, or host) presses Escape in Control Central, leaves the
#             question open 45 s and says No: nobody may be dropped, and the race runs to its end
#   pausequit once the race runs the first client quits from the pause menu: it comes to the Multiplayer screen, told "You left the race.", and
#             leaves from there; the host races on to the end
#   hostclose once the race runs the host's window is closed (SIGTERM): every client comes to the Multiplayer screen, told "The host closed the game."
#   hostkill  the same with the host killed (SIGKILL, no goodbye): "Connection to the host lost."
#   joinafter the race runs to its end with the guest still in the game; the host, back in Control Central, takes joins again (mark:net_reopen),
#             and a second client joins it (the host logs mark:joined=2, the client reaches Control Central)
#   lostjoin  with CLIENTS=2 (the default of this mode): the first client is killed (SIGKILL) once the race runs; the others race all three segments to the end and are
#             told who was lost; the host, back in Control Central, frees the lost guest's seat and takes joins again (mark:net_reopen), a new client joins it
#             (mark:joined=3) and the host holds no more than two seats (mark:seats), not three
#   guestkill with CLIENTS=2: once the race runs the first client is killed (SIGKILL); the host and the other client, still racing, are told once after
#             the race which player was lost (the host: "... connection lost.", the guest, who cannot tell: "... left the race."; mark:net_others=)
#   guestclose guestkill, but the first client's window is closed in the race (no question in a net race): that client leaves at once by the normal exit
#             (status 0, "exit: clean", the others told it left the race)
#   hostwindow hostclose, but the host's window is closed in the race: the host exits by itself (status 0) and every client is told "The host closed the game." 
#   leavecentral nobody races: the client (ASKER=host: the host) leaves Control Central with Esc and Yes and comes to the Multiplayer screen, saying nothing, and a
#             guest joins the host's game again from there
#             (mark:net_back=exit; Game Mode is not shown); with the host gone its guest is told so and comes there too (closed), a host whose guest left stays
#   kick      nobody races: the host puts its guest out of the lobby (its panel clicked, Yes): the guest goes to the Multiplayer screen, saying nothing
#             (mark:net_back=kicked), the host stays
#   lastguest as pausequit, and the host, its only guest gone, comes to Control Central with the game open again (mark:net_reopen, not Game Mode):
#             a second client then joins it (the host logs mark:joined=2, the client reaches Control Central)
#   setup     both machines in Restomod: the client opens the SETUP panel from its car card, changes the first two rows and stays in it; the
#             host starts (SETUP_WAIT ms, 40000, after the client is seated): the panel gives way and the race runs. The client's captures are
#             kept in OUT_DIR/client/shots; HOST_COLOURS_OFF=1 hosts without car colours, GAME_ARGS=--german runs every machine in German,
#             SETUP_CLIENT_PROFILE=stock gives the client its own mode (it plays in the host's)
#   warrior   the host's Warrior decides for the session: the client picks its car with the arrows (two steps up from Control Central's start car) and
#             WARRIOR_EXPECT=yes (the default) wants it to reach the Warrior (car 11: mark:car=11), no wants the
#             arrows to go past it (7, then 0). The machines' mode files: WARRIOR_HOST_CFG, WARRIOR_CLIENT_CFG ("key=value ..." for the host's, the
#             client's restomod.cfg, e.g. "unlock_level=0" for a Warrior off), WARRIOR_HOST_PROFILE=stock gives the host Stock '96 (the client's is
#             Restomod, and it plays in the host's); the host starts WARRIOR_WAIT ms (3000) after the client's last pick reached it (WARRIOR_CLIENT_LAG ms: the client's picks come that much later, a slow machine's)
#             WARRIOR_RACE=0: nobody races, the run ends once the client's last pick has reached the host (the picks are what is checked; the race is
#             tools/link_loopback_warrior.sh's, every night)
# Every instance runs with TNFS_NET_LOOPBACK=1: no game of the network is listed, joined or answered, only this run's own (a scripted host joined a real
# game on the LAN before).
# Every instance races with TNFS_REFRESH_HZ=30 (a player's setting: each race step drawn once, no frame between two steps): half the
# drawing of the default 60, the same steps and standings (under ASan net_quit_join_after at CLOCK_RATE=4: 704 s to 515 s). HOST_ENV /
# CLIENT_ENV can set another rate.
# The steps do not wait on wall-clock times: TNFS_INPUT_SETTLE sequences each script (an event comes a pause after the one before,
# a click once the screen has stilled) and where one machine depends on another the script holds on a line the game logs
# (platform_sdl3.c's WAIT; the "mark:..." lines): the first guest starts with the host (guest k+1 when the host logs mark:joined=k),
# a guest picks the game once it logs mark:game_listed, the host presses Start once every guest has joined (mark:joined=N), and the steps after the race
# come after mark:race_over. A step that does not come in time stops the run with the step named: "input script: step N: WAIT text
# timed out after S s" (the instance exits with status 3) and this script says so and which machine. Any other machine that exits
# with a non-zero status before the run's end stops the rest the same way, and the script names it with its status and last log lines.
# usage: tools/link_loopback.sh BUILD_DIR [finish|continue|quit|quitclick|refused|stay|pausequit|lastguest|joinafter|lostjoin|guestkill|guestclose|hostwindow|leavecentral|kick|hostclose|hostkill|setup|warrior] [OUT_DIR]
# Environment:
#   NET_KEY                an encrypted game: the host runs with --net-key NET_KEY (K7QM-2FXD-9RTA-HC4P) and every guest joins at 127.0.0.1:PORT#NET_KEY; the key must
#                          appear in no log
#   TYPED=1                the guests type the host's address instead: no --net-host; in the Join screen HOST IP's dialog gets
#                          127.0.0.1:PORT (and #NET_KEY with a key: the type turns INTERNET), then a click on CONNECT, which must log
#                          mark:join_connect=found (clients only: no viewers)
#   NET_PROXY="--delay 100 --jitter 25 --loss 1"  the guests join through tools/udp_delay_proxy.py (on the host's port + 10) with these options:
#                          a slow or bad line on one machine; --delay is one way
#   BASE_PORT (15000)      the host's UDP port, the clients' the ones after it: the first block tried. A run takes the first block from
#                          there (in steps of 20) whose ports nothing has bound and no other run has claimed (tools/free_udp_ports.py
#                          with the claims in TNFS_LINK_LOCKS, default $TMPDIR/tnfs_link_ports), so two runs on a machine, from any
#                          worktree, never share a host's port; the line "ports: host N" says which. BASE_PORT_FIXED=1 takes BASE_PORT as it is.
#   CLIENTS (1), VIEWERS (0)  machines that join: "client" on 15001, "client2" ..., then the watching ones ("viewer", ...)
#   HOST_CFG="key=value ..." the host is in Restomod with these lines in its restomod.cfg (e.g. "single_race_traffic=1"); the guests keep their own
#   EXPECT_CARS=N          every machine must have started its race with N cars (mark:race_cars)
#   HOST_STEPS=items        input script items the host runs before it starts the race (e.g. a click on the race type's arrow: "1000:CLICK:317:352")
#   STEP_TIMEOUT (120)     seconds a step may wait for a line of another machine (the game listed, a guest seated)
#   RACE_TIMEOUT (900)     seconds the race may take, from the Start to mark:race_over (slower under ASan: raise it)
#   OVERALL (3600)         the whole run's limit, seconds (each instance also runs under timeout -k 5)
#   SETTLE (1500)          TNFS_INPUT_SETTLE, ms
#   CLOCK_RATE (1)         TNFS_CLOCK_RATE of every machine: the race's clock that many times faster (2..8), the same steps and standings; the race is
#                          lockstep, so a machine ahead waits for the others, and the network's timeouts count wall-clock time
#   HOST_ENV / CLIENT_ENV="VAR=value ..."  environment of the host / of every client (the host-only rules: HOST_ENV="TNFS_WEATHER=rain
#                          TNFS_REVERSE=1"; the clients' logs then say "session rules" on a build that has them)
#   CLIENT_CONFIG=FILE     the first client's config.dat (its name, car and gearbox)
#   CAPTURE_EVERY=N        also keeps every Nth frame in OUT_DIR/NAME/cap (PPMs: delete them after)
#   CLIENT_IDLE=1          the clients press nothing after the race (only the host answers the screens)
#   AFTER="ms:KEY,..."     the steps after the race (each ms after the one before) instead of the mode's
#   STALL=NAME             that machine's whole loop, its transport too, sleeps STALL_MS ms (3000) once at race tick STALL_AT (300), as a dragged window
#                          or a slow disk would hold it (TNFS_TEST_STALL_MS/_AT); it must log the stall and no machine may give its race up
# The logs stay in OUT_DIR (default: a new temporary directory); every machine's "race over" standings must match the host's.
set -euo pipefail

build=${1:?usage: tools/link_loopback.sh BUILD_DIR [finish|continue|quit|quitclick|refused] [OUT_DIR]}
mode=${2:-finish}
closing=0
hostwin=0
[ "$mode" = hostwindow ] && hostwin=1 && mode=hostclose   # hostclose with the host's window closed in the race, not SIGTERM
[ "$mode" = guestclose ] && closing=1 && mode=guestkill   # guestkill with the first client's window closed and its Exit question answered Yes, not killed
exe=$(cd "$build" && pwd)/tnfs
out=${3:-$(mktemp -d -t tnfs_link)}
clients=${CLIENTS:-1}
[ "$mode" = lostjoin ] && clients=${CLIENTS:-2}   # a host and two guests, one of them lost
viewers=${VIEWERS:-0}
step_timeout=${STEP_TIMEOUT:-120}
race_timeout=${RACE_TIMEOUT:-900}
overall=${OVERALL:-3600}
settle=${SETTLE:-1500}
# a machine's player folder (config.dat keeps the last race settings: a race type that makes a link game show the standings alone, not the segment results the scripts wait for) is the one of a fresh player, whatever an
# earlier run into the same OUT_DIR left (ctest's out folder is the same every time: a rerun failed at "WAIT mark:results=segment" with it)
if [ -d "$out" ]; then
    find "${out:?}" -mindepth 3 -maxdepth 3 -type d -name user -path '*/mods/user' -prune -exec rm -rf {} +
fi
cd "$(dirname "$0")/.."
tools=$PWD/tools
. "$tools/pids.sh"
# a signal to a game's children, and how many there were to signal (a count and a word: the failure's GATE-LOG line says it, so a platform whose process table is empty shows at once)
kill_note=""
signal_children() {
    local sig=$1 pid=$2 n
    n=$(pids_children "$pid" | grep -c .)
    kill_note="$kill_note $sig:$n"
    pids_signal_children "$sig" "$pid"
}
[ -x "$exe" ] || { echo "no $exe" >&2; exit 2; }
humans=$((1 + clients + viewers))
quit=0
case $mode in pausequit | lastguest) quit=1 ;; esac
ports=$humans
{ [ "$mode" = lastguest ] || [ "$mode" = joinafter ] || [ "$mode" = lostjoin ]; } && ports=$((humans + 1))   # the late client's
late=client$((clients + 1))   # the one that joins the host's game after it opened again (client2 when there is one client before it)

wait_for() { printf '0:WAIT:%s:%s' "$1" "$2"; }   # the script holds for a line of the game's
# EA's movie, the title and Game Mode each take their own press (one press per screen): the script waits for each
# screen's line before pressing on it, then Game Mode: Network; the service; the host/join box
# no Esc a fixed time after the start or after the title (both screens close themselves; a late Esc found the next screen already marked and its WAIT timed out): the movie is skipped once its mark is there.
# The boot screen and the title are cut short by a Left sent only when the next mark has not come within 1 s (ELSE): a key ends either hold
start="0:ELSE:LEFT:1,$(wait_for mark:movie= "$step_timeout"),500:ESC,$(wait_for mark:screen=title "$step_timeout"),0:ELSE:LEFT:1,$(wait_for mark:screen=game_mode "$step_timeout")"
# the name box opens when the network's port has been opened (seconds, more in a sanitizer build under load): its Enter waits for its mark, not a time
nav="$start,1500:DOWN,1000:ENTER,$(wait_for mark:screen=name_box "$step_timeout"),500:ENTER,$(wait_for mark:screen=network "$step_timeout")"
hosting="$(wait_for mark:screen=host "$step_timeout"),1000:CLICK:80:448"   # the Host a race screen: HOST RACE at the foot's left (its type and port as they are; --net-port binds)
# the Multiplayer screen opens on Host a race; Right is Join a race, Down Watch a race
host="$nav,1000:ENTER,$hosting,$(wait_for "mark:joined=$((humans - 1))" "$((step_timeout + 60 * humans))"),${HOST_STEPS:+$HOST_STEPS,}1000:CLICK:40:450"
# Join a race and Watch a race open their screen: a click on SEARCH RACES (headless, 640 wide) opens the games box, which picks the host's race,
# there as it opens or as soon as it shows up
pick="$(wait_for mark:screen=join "$step_timeout"),1000:CLICK:104:392,$(wait_for mark:game_listed "$step_timeout"),500:ENTER"
# TYPED=1: HOST IP's dialog takes the whole address (@PORT@ is the host's port, known once claimed), in TEXT items of at most 15 characters;
# a line with ':' or '#' fills IP, port and key at once; then CONNECT (the foot, at the left)
if [ -n "${TYPED:-}" ]; then
    typed="1000:TEXT:127.0.0.1:@PORT@"
    [ -n "${NET_KEY:-}" ] && typed="$typed,300:TEXT:#${NET_KEY:0:13},300:TEXT:${NET_KEY:13}"
    pick="$(wait_for mark:screen=join "$step_timeout"),1000:DOWN,1000:ENTER,$(wait_for mark:dialog=host_ip "$step_timeout"),$typed,500:ENTER,1000:CLICK:80:448,$(wait_for mark:join_connect=found "$step_timeout")"
fi
client="$nav,1000:RIGHT,1000:ENTER,$pick"
viewer="$nav,1000:DOWN,1000:ENTER,$pick"   # without a car

# The steps after the race, each a pause after the one before
race_over=$(wait_for mark:race_over "$race_timeout")
case $mode in
finish)   after=""; races=1 ;;
continue) after="10000:ENTER,20000:ENTER,$(wait_for mark:race_over "$race_timeout")"; races=2 ;;
quit | quitclick)
          yes=Y
          [ "$mode" = quitclick ] && yes=CLICK:230:262  # the box's Yes
          after="10000:ENTER,18000:CLICK:320:403,10000:$yes,13000:DOWN,1000:DOWN,2000:ENTER,3000:Y"
          races=1 ;;
refused)  races=0 ;;   # HOST_ENV=TNFS_FAKE_HOST_TRACK=N: the client leaves the game, told why, and races nothing
stay)     after=""; races=1
          ask="4000:ESC,45000:N"
          # the host starts only after the guest's answer: its Start waits longer than the guest's question stays open
          if [ "${ASKER:-client}" = host ]; then
              host="${host%,1000:CLICK:40:450},$ask,6000:CLICK:40:450"
          else
              client="$client,$(wait_for mark:screen=central "$step_timeout"),$ask"
              host="${host%,1000:CLICK:40:450},75000:CLICK:40:450"
          fi ;;
pausequit | lastguest | hostclose | hostkill) after=""; races=1 ;;
leavecentral)
          # nobody races: the client (ASKER=host: the host) leaves Control Central with Esc and Yes
          after=""; races=0
          leave="1000:ESC,0:ELSE:ESC:3,$(wait_for mark:yes_no "$step_timeout"),500:Y"   # the Yes once the box is up (a second Escape when the first came while Central was still loading)
          if [ "${ASKER:-client}" = host ]; then
              host="${host%,1000:CLICK:40:450},$leave"   # after its wait for the guest to join
          else
              client="$client,$(wait_for mark:screen=central "$step_timeout"),$(wait_for mark:car= "$step_timeout"),$leave"   # its card drawn
              # from Multiplayer the guest joins the same game again (the service and the host's record are as they were: the notes' B1 and B4)
              # its Right once Multiplayer has faded in (mark:screen=network, said after the fade; watched from the Yes: a WAIT for it right
              # behind a WAIT for mark:net_back=exit would be armed too late, the two lines come without the script reading in between)
              client="$client,$(wait_for mark:screen=network "$step_timeout"),300:RIGHT,1000:ENTER,$pick,$(wait_for mark:screen=central "$step_timeout")"
              host="${host%,1000:CLICK:40:450}"
          fi ;;
guestkill) after=""; races=1 ;;
kick)     # nobody races: the host puts its guest out of the lobby (the guest's panel clicked, Yes)
          after=""; races=0
          host="${host%,1000:CLICK:40:450},${KICK_STEPS:-3000:CLICK:240:14,3000:SHOT:ask,2000:Y}"
          client="$client,$(wait_for mark:screen=central "$step_timeout")" ;;
lostjoin) std=$(wait_for mark:results=standings "$step_timeout"); after="$std,1000:ENTER,5000:ENTER,$race_over,$std,1000:ENTER,5000:ENTER,$race_over,$std,1000:ENTER,3000:ENTER"; races=3 ;;   # three humans: a link cup skips the segment and track results, each segment ends on its standings and the checkpoint menu after it
joinafter) seg=$(wait_for mark:results=segment "$step_timeout"); after="$seg,1000:ENTER,5000:ENTER,$race_over,$seg,1000:ENTER,5000:ENTER,$race_over,$seg,1000:ENTER,$(wait_for mark:results=track "$step_timeout"),1000:ENTER,$(wait_for mark:results=best_totals "$step_timeout"),1000:ENTER,3000:ENTER"; races=3 ;;   # the track has three segments: on to the third, its three results screens, and Control central on the Finish menu
          # the third's results also wait for their mark: the track's winner sees the win movie first (23 s), and an Enter a fixed time after the race skipped the movie, not the results, which then held 120 s for a press
setup | warrior) after=""; races=1 ;;
*) echo "mode: finish, continue, quit, quitclick, refused, stay, pausequit, lastguest, joinafter, lostjoin, guestkill, guestclose, hostwindow, leavecentral, kick, hostclose, hostkill, setup or warrior" >&2; exit 2 ;;
esac
[ -n "${AFTER:-}" ] && after=$AFTER
steps="$race_over${after:+,$after}"
[ "$mode" = leavecentral ] || [ "$mode" = kick ] && steps=""
told="mark:banner=The host's track"   # a WAIT text: 31 bytes at most, no comma
[ "$mode" = refused ] && steps=$(wait_for "$told" "$step_timeout")
# the quit flows: `why` is how the client is told it is back, `back` its steps from there: the banner seen, the tiles left, Exit at Game Mode
case $mode in
pausequit | lastguest) why=left banner="mark:banner=You left the race." ;;
hostclose) why=closed banner="mark:banner=The host closed" ;;
hostkill)  why=lost banner="mark:banner=Connection to the" ;;
*)         why="" ;;
esac
if [ -n "$why" ]; then
    back="$(wait_for "$banner" "$race_timeout"),500:SHOT:back,4000:ESC,$(wait_for mark:screen=game_mode "$step_timeout"),2000:DOWN,1000:DOWN,2000:ENTER,3000:Y"
    quitting="$(wait_for mark:race_keys "$step_timeout"),8000:ESC,$(wait_for mark:race_menu "$step_timeout"),1000:UP,1000:ENTER,1000:Y"
fi
if [ "$mode" = warrior ]; then
    # the client picks its car once seated: from the start car (6) two steps up the arrows' list, which holds the Warrior only when the session's host offers it
    # each click waits for the car mark its arrow logs (mark:car=N, the click's own reaction), so a slow machine does not get the next click on top of the last one, and a pick that did
    # not take ends the step with the missing mark named in the log ("input script: step N timed out: mark:car=")
    picks=""
    for _ in 1 2; do picks="$picks,900:CLICK:320:195,$(wait_for mark:car= "$step_timeout")"; done
    # the host starts once the client's last pick has reached it (the host logs mark:opponent=<the car> for each pick the guest makes), not a fixed time after the join: on a slow machine
    # the picks take longer and a fixed time started the race under them (the client's clicks were lost and its picks never logged). The last pick is the Warrior (car 11) when the host offers
    # it and the car after the last (0) when not. A pick that never reaches the host ends the step (the wait's own timeout) and the run fails.
    last=0; [ "${WARRIOR_EXPECT:-yes}" = yes ] && last=11
    host="$nav,4000:ENTER,$hosting,$(wait_for "mark:joined=$((humans - 1))" "$((step_timeout + 60 * humans))"),$(wait_for "mark:opponent=$last" "$((step_timeout + ${WARRIOR_CLIENT_LAG:-0} / 1000))")"
    client="$client,$(wait_for mark:screen=central "$step_timeout"),$((6000 + ${WARRIOR_CLIENT_LAG:-0})):SHOT:pre$picks,1000:SHOT:picked"
    if [ "${WARRIOR_RACE:-1}" = 0 ]; then races=0 steps=""; else host="$host,${WARRIOR_WAIT:-3000}:CLICK:40:450"; fi
fi
if [ "$mode" = setup ]; then
    host="$nav,4000:ENTER,$hosting,$(wait_for "mark:joined=$((humans - 1))" "$((step_timeout + 60 * humans))"),${SETUP_WAIT:-40000}:CLICK:40:450"
    entered="$(wait_for mark:card= "$step_timeout"),4000"
    # a guest whose own mode is not the host's is told the host's on entering (4 s, and a click only ends the notice): its click comes after it
    [ "${SETUP_CLIENT_PROFILE:-restomod}" = restomod ] || entered="$(wait_for mark:notice=Host "$step_timeout"),500:SHOT:notice,5500"
    client="$client,$entered:CLICK:170:200,$(wait_for mark:net_setup=open "$step_timeout"),2000:SHOT:setup_open,500:RIGHT,1000:SHOT:setup_colour,500:DOWN,1000:RIGHT,1000:SHOT:setup_gears,500:ESC,3000:SHOT:setup_closed,1000:CLICK:170:200,3000:SHOT:setup_again,$(wait_for mark:net_setup=taken "$step_timeout")"
fi

run() {  # name script port [args...]
    local name=$1 script=$2 port=$3
    shift 3
    [ "$mode" = warrior ] && rm -rf "${out:?}/${name:?}"   # the car a machine saved last run is its start car: the arrows count from the same one every time
    mkdir -p "$out/$name/mods" "$out/$name/shots"
    if [ "$name" = client ] && [ -n "${CLIENT_CONFIG:-}" ]; then
        mkdir -p "$out/$name/mods/user" && cp "$CLIENT_CONFIG" "$out/$name/mods/user/config.dat"
    fi
    [ -n "${CAPTURE_EVERY:-}" ] && mkdir -p "$out/$name/cap"
    # the host's-track banner is Restomod's (Stock and Restored keep the original's "Connection Terminated"): a refused run's clients are Restomod
    if [ "$mode" = refused ] && [ "$name" != host ]; then
        mkdir -p "$out/$name/mods/user" && printf 'profile=restomod\n' > "$out/$name/mods/user/port.cfg"
    fi
    if [ "$mode" = setup ]; then
        local own=restomod
        [ "$name" = host ] || own=${SETUP_CLIENT_PROFILE:-restomod}
        mkdir -p "$out/$name/mods/user" "$out/$name/shots" && printf 'profile=%s\n' "$own" > "$out/$name/mods/user/port.cfg"
        if [ "$name" = host ] && [ -n "${HOST_COLOURS_OFF:-}" ]; then printf 'extra_liveries=0\n' > "$out/$name/mods/user/restomod.cfg"; fi
    fi
    if [ "$mode" = warrior ]; then
        local own=restomod cfg=${WARRIOR_CLIENT_CFG:-}
        [ "$name" = host ] && own=${WARRIOR_HOST_PROFILE:-restomod} && cfg=${WARRIOR_HOST_CFG:-}
        mkdir -p "$out/$name/mods/user" && printf 'profile=%s\n' "$own" > "$out/$name/mods/user/port.cfg"
        # shellcheck disable=SC2086
        [ -z "$cfg" ] || printf '%s\n' $cfg > "$out/$name/mods/user/$own.cfg"
    fi
    if [ -n "${HOST_CFG:-}" ] && [ "$name" = host ]; then
        mkdir -p "$out/$name/mods/user" && printf 'profile=restomod\n' > "$out/$name/mods/user/port.cfg"
        # shellcheck disable=SC2086
        printf '%s\n' $HOST_CFG > "$out/$name/mods/user/restomod.cfg"
    fi
    local extra=${HOST_ENV:-}
    local more_args=${GAME_ARGS:-}
    [ "$name" = host ] && more_args=${HOST_ARGS:-$more_args}   # HOST_ARGS=--german: the host only (the keys of the other machines' scripts are English's)
    [ "$name" != host ] && extra=${CLIENT_ENV:-}
    [ "$name" = host ] && [ -n "${NET_KEY:-}" ] && more_args="$more_args --net-key $NET_KEY"   # an encrypted game: the host has the invite key, the guests have it in the host's address
    [ "$mode" = setup ] && extra="$extra TNFS_SHOT_DIR=$out/$name/shots"
    [ "$name" = "${STALL:-}" ] && extra="$extra TNFS_TEST_STALL_MS=${STALL_MS:-3000} TNFS_TEST_STALL_AT=${STALL_AT:-300}"
    # hostclose on Windows: the host's window is closed from outside, and only a game with a window gets the close message (taskkill posts WM_CLOSE to windows; the dummy driver has none, so no goodbye leaves). The host runs with the windows driver there (run 47714092546: 79 s, the guest told)
    local video=dummy
    if [ "$name" = host ] && [ "$mode" = hostclose ] && pids_windows; then video=windows; extra="$extra SDL_RENDER_DRIVER=software"; fi
    set +e
    env TNFS_REFRESH_HZ=30 $extra TNFS_CAPTURE_DIR=${CAPTURE_EVERY:+$out/$name/cap} TNFS_CAPTURE_EVERY=${CAPTURE_EVERY:-} SDL_VIDEO_DRIVER=$video SDL_AUDIO_DRIVER=dummy TNFS_NET_LOOPBACK=1 TNFS_CLOCK_RATE="${CLOCK_RATE:-1}" \
        TNFS_SHOT_DIR="$out/$name/shots" TNFS_VERBOSE=1 TNFS_AUTOPILOT=1 TNFS_INPUT_SETTLE="$settle" TNFS_INPUT_SCRIPT="$script" \
        timeout -k 5 "$overall" "$exe" ${GAME_ARGS:-} --user "$out/$name/mods/user" --net-port "$port" "$@" $more_args >"$out/$name/log" 2>&1 &
    local pid=$!
    echo "$pid" >"$out/$name/pid"
    wait "$pid"
    echo $? >"$out/$name/rc"
}

logged_marks() { grep -a "^$1" "$out/$2/$counted" 2>/dev/null | tr "\n" " " | cut -c1-120; }   # the lines a machine logged that start with $1, for a verdict that says what it saw
counted=log   # the log the counts read: the whole one while the run goes on, the one kept at its end (log.done) for the verdicts
logged() { local n; n=$(grep -ac "^$1" "$out/$2/$counted" 2>/dev/null || true); echo "${n:-0}"; }   # how many times a machine logged a line of its own (at the start of a line: the script's own "waiting for mark:..." lines do not count)

# waits (at most `limit` s) until `test` (a command) holds; false on a machine's step timing out, a machine's other failure, or the limit
failed_step=""
# true (and the failed_step named) when a machine has exited with a non-zero status: 3 is a step that timed out, any other is a crash
# or a failed start (its last log lines say which)
died() {
    local m rc
    for m in $machines; do
        [ -f "$out/$m/rc" ] || continue
        rc=$(cat "$out/$m/rc")
        [ "$rc" = 0 ] && continue
        [ "$mode" = hostkill ] && [ "$m" = host ] && continue
        { [ "$mode" = guestkill ] || [ "$mode" = lostjoin ]; } && [ "$m" = client ] && continue
        if [ "$rc" = 3 ]; then
            failed_step="$m: $(grep -a 'input script: step' "$out/$m/log" | grep -a -m1 'timed out' || grep -a 'input script: step' "$out/$m/log" | head -1)"
        else
            failed_step="$m: exited with status $rc before the run ended; its last log lines:
$(tail -n 5 "$out/$m/log" | sed 's/^/    /')"
        fi
        return 0
    done
    return 1
}
await() {  # description limit test...
    local what=$1 limit=$2 t=0
    shift 2
    while :; do
        died && return 1
        "$@" && return 0
        [ "$t" -ge "$limit" ] && { failed_step="nothing came in ${limit} s: $what"; return 1; }
        sleep 2
        t=$((t + 2))
    done
}

host_hosted() { [ "$(logged mark:game_hosted host)" -ge 1 ]; }
joined() { [ "$(logged "mark:joined=$1" host)" -ge 1 ]; }
over_everywhere() { for m in $machines; do [ "$(logged mark:race_over "$m")" -ge "$races" ] || return 1; done; }
all_exited() { for m in $machines; do [ -f "$out/$m/rc" ] || return 1; done; }
told_everywhere() { for m in $machines; do [ "$m" = host ] || [ "$(logged "$told" "$m")" -ge 1 ] || return 1; done; }
reopened() { [ "$(logged mark:net_reopen host)" -ge 1 ]; }
last_race_start() { [ "$(logged mark:race_start host)" -ge "$races" ]; }
client_gone() { [ -f "$out/client/rc" ]; }
# with more than one guest the others, still racing, are told after the race who left it (mark:net_others=)
told_who_left() { [ "$clients" -lt 2 ] && return 0; for m in $machines; do [ "$m" = client ] || [ "$(logged mark:net_others= "$m")" -ge 1 ] || return 1; done; }
quit_done() { client_gone && [ "$(logged mark:race_over host)" -ge 1 ]; }
clients_gone() { for m in $machines; do [ "$m" = host ] || [ -f "$out/$m/rc" ] || return 1; done; }
done_all() {
    case $mode in
    finish | continue | stay | setup) over_everywhere ;;
    warrior) if [ "$races" = 0 ]; then [ "$(logged "mark:opponent=$last" host)" -ge 1 ] && [ "$(logged "mark:car=$last" client)" -ge 1 ]; else over_everywhere; fi ;;
    refused) told_everywhere ;;
    pausequit) quit_done && told_who_left ;;
    guestkill) [ "$(logged mark:net_others= host)" -ge 1 ] && [ "$(logged mark:net_others= client2)" -ge 1 ] ;;
    joinafter) [ "$(logged "mark:joined=$humans" host)" -ge 1 ] && [ "$(logged mark:screen=central client2)" -ge 1 ] ;;
    lostjoin) [ "$(logged "mark:joined=$humans" host)" -ge 1 ] && [ "$(logged mark:screen=central "$late")" -ge 1 ] ;;
    leavecentral) left_central ;;
    kick) [ "$(logged mark:net_back= client)" -ge 1 ] && [ "$(logged mark:screen=network client)" -ge 1 ] ;;
    lastguest) quit_done && [ "$(logged mark:joined=2 host)" -ge 1 ] && [ "$(logged mark:screen=central client2)" -ge 1 ] ;;
    hostclose | hostkill) clients_gone ;;
    *) all_exited ;;
    esac
}
# leavecentral: the one who left is on the Multiplayer screen (mark:net_back=exit); with the host gone its guests are too (closed)
left_central() {
    if [ "${ASKER:-client}" = host ]; then
        [ "$(logged mark:net_back=exit host)" -ge 1 ] && [ "$(logged mark:net_back=closed client)" -ge 1 ]
    else
        [ "$(logged mark:net_back=exit client)" -ge 1 ] && [ "$(logged mark:screen=central client)" -ge 2 ]   # and in the host's game again
    fi
}
racing_everywhere() { for m in $machines; do [ "$(logged mark:race_keys "$m")" -ge 1 ] || return 1; done; }
# the host gone while all race: its window closed (SIGTERM to the game itself, not to its timeout, which would kill it 5 s later) or the game itself killed
host_gone() {
    sleep 10
    if [ "$mode" = hostclose ]; then signal_children TERM "$(cat "$out/host/pid")"; else signal_children KILL "$(cat "$out/host/pid")"; fi
}

rm -f "$out"/*/rc "$out"/*/pid "$out"/*/log "$out"/*/log.done   # an OUT_DIR used before: its old status and logs are not this run's (cleared before any machine starts)
machines=host
# whatever way this script ends (the end, a failed step, ctest's TIMEOUT or an interrupt), no instance outlives it holding its ports
# the guests first, then the host once they are gone (10 s at most): a host stopped first says goodbye, and a guest that hears it before its own TERM goes back
# to Multiplayer ("closed") and fails a run that had passed (net_quit_join_after, 2026-12-07)
guests_gone() { local m; for m in $machines; do [ "$m" = host ] || [ -f "$out/$m/rc" ] || return 1; done; }
stop_machines() {
    local m n=0
    for m in $machines; do
        [ "$m" = host ] || [ -f "$out/$m/rc" ] || pids_signal TERM "$(cat "$out/$m/pid" 2>/dev/null)"
    done
    while ! guests_gone && [ "$n" -lt 50 ]; do sleep 0.2; n=$((n + 1)); done
    [ -f "$out/host/rc" ] || pids_signal TERM "$(cat "$out/host/pid" 2>/dev/null)"
}
stop_all() {
    stop_machines
    [ -n "$claimed_port" ] && python3 -I -c 'import sys; sys.path.insert(0, sys.argv[1]); import free_udp_ports as F; F.release(sys.argv[2], int(sys.argv[3]))' "$tools" "$locks" "$claimed_port" || true
    claimed_port=""
    [ -n "$proxy_pid" ] && kill "$proxy_pid" 2>/dev/null || true
    proxy_pid=""
}
proxy_pid=""
trap 'stop_all' EXIT
trap 'stop_all; exit 143' INT TERM HUP
port=${BASE_PORT:-15000}
claimed_port=""
if [ -z "${BASE_PORT_FIXED:-}" ] && command -v python3 >/dev/null 2>&1; then
    locks=${TNFS_LINK_LOCKS:-${TMPDIR:-/tmp}/tnfs_link_ports}
    if picked=$(python3 -I "$tools/free_udp_ports.py" "$port" "$ports" --lock-dir "$locks"); then
        port=$picked claimed_port=$picked
    else
        echo "FAIL: no free block of $ports UDP ports from $port" >&2
        exit 2
    fi
fi
echo "ports: host $port"
join_port=$port
if [ -n "${NET_PROXY:-}" ]; then   # the guests reach the host through a relay that delays, spreads, drops or stalls what both send
    join_port=$((port + 10))
    mkdir -p "$out"
    # shellcheck disable=SC2086
    python3 -I "$tools/udp_delay_proxy.py" --listen "$join_port" --to "$port" $NET_PROXY >"$out/proxy.log" 2>&1 &
    proxy_pid=$!
    disown "$proxy_pid"   # the run's closing wait is for the machines alone: the relay never ends by itself
    echo "proxy: $join_port -> $port ($NET_PROXY)"
fi
host_steps=$steps
[ "$mode" = refused ] && host_steps=""   # the host is told nothing: only its guests leave
[ -n "$why" ] && host_steps=""
[ "$hostwin" = 1 ] && host_steps="$(wait_for mark:race_keys "$race_timeout"),5000:CLOSE"   # the host's window is closed in the race
# the host's game opens again once its guest is gone, and a second guest joins it
[ "$mode" = joinafter ] && host_steps="$steps,$(wait_for "mark:joined=$humans" "$((step_timeout + 60 * humans))")"
[ "$mode" = lostjoin ] && host_steps="$steps,$(wait_for "mark:joined=$humans" "$((step_timeout + 60 * humans))")"   # the late guest is the one after the guests that raced
# lastguest: once alone, one Enter leaves the segment results and one takes Control central on the Finish menu, as joinafter does
[ "$mode" = lastguest ] && host_steps="$(wait_for "${ALONE_BANNER:-mark:banner=Player left. Others}" "$race_timeout")${ALONE_SHOT:+,0:SHOT:alone},$(wait_for mark:net_reopen "$race_timeout"),$(wait_for mark:results=segment "$step_timeout"),2000:ENTER,3000:ENTER,$(wait_for mark:joined=2 "$step_timeout")"
run host "$host${host_steps:+,$host_steps}" "$port" &
ok=1
# the first guest starts with the host, not once it hosts: its join box asks for the games again every 200 ticks and picks the host's as soon as it shows up
# (mark:game_listed), so the two start-ups overlap (they took 23 s and 21 s one after the other)
for i in $(seq 1 $((clients + viewers))); do
    [ "$ok" = 1 ] || break
    kind=client script=$client k=$i
    [ "$i" -gt "$clients" ] && kind=viewer script=$viewer k=$((i - clients))
    name=$kind
    [ "$k" -gt 1 ] && name=$kind$k
    # a guest starts once the one before has joined (the host logs mark:joined=N for the N-th guest); with GUESTS_TOGETHER every guest starts
    # with the host, and their join boxes pick the race in any order (lostjoin: 25 s less)
    [ "$i" -gt 1 ] && [ -z "${GUESTS_TOGETHER:-}" ] && { await "guest $((i - 1)) joining (mark:joined=$((i - 1)))" "$((step_timeout + 60))" joined "$((i - 1))" || { ok=0; break; }; }
    machines="$machines $name"
    after_steps=$steps
    [ "$kind" = client ] && [ -n "${CLIENT_IDLE:-}" ] && after_steps=$race_over   # the client's user answers none of the screens
    [ "$mode" = lostjoin ] && [ "$name" != client ] && after_steps="$after_steps,120000:SHOT:hold"   # the guest that stayed holds on in Control Central until the late guest has joined (the host counts two seats then)
    if [ -n "$why" ]; then
        after_steps=$back
        [ "$quit" = 1 ] && after_steps=""
        [ "$quit" = 1 ] && [ "$name" = client ] && after_steps="$quitting,$back"
    fi
    [ "$closing" = 1 ] && [ "$name" = client ] && after_steps="$(wait_for mark:race_keys "$step_timeout"),5000:CLOSE"
    if [ -n "${TYPED:-}" ]; then
        run "$name" "${script//@PORT@/$join_port}${after_steps:+,$after_steps}" $((port + i)) &
    else
        run "$name" "$script${after_steps:+,$after_steps}" $((port + i)) --net-host 127.0.0.1:"$join_port${NET_KEY:+#$NET_KEY}" &
    fi
done
[ "$ok" = 1 ] && { await "the host hosting a game (mark:game_hosted)" "$step_timeout" host_hosted || ok=0; }
if [ "$mode" = lostjoin ] && [ "$ok" = 1 ]; then   # the first client is killed once the race runs: the host and the other guest race on and are told after it
    await "every machine racing (mark:race_keys)" "$race_timeout" racing_everywhere && { sleep 10; [ "$closing" = 1 ] || signal_children KILL "$(cat "$out/client/pid")"; } || ok=0
fi
if { [ "$mode" = lastguest ] || [ "$mode" = joinafter ] || [ "$mode" = lostjoin ]; } && [ "$ok" = 1 ]; then
    # joinafter: the whole run (three segments) comes first, each race_over wait having its own bound; a sanitizer build on a slow runner took over 900 s for them all
    reopen_timeout=$race_timeout
    { [ "$mode" = joinafter ] || [ "$mode" = lostjoin ]; } && reopen_timeout=$((race_timeout * 3))
    # LATE_EARLY: the late guest starts with the host's last segment, not once the game is open again: its start-up (20 s) overlaps the race,
    # and its games box asks every 200 ticks and picks the race once it is listed (a game shut for its race answers no search)
    if [ -n "${LATE_EARLY:-}" ]; then
        await "the host's last segment racing (mark:race_start)" "$reopen_timeout" last_race_start || ok=0
        [ "$ok" = 1 ] && { machines="$machines $late"; run "$late" "$client,$(wait_for mark:screen=central "$step_timeout")" $((port + clients + 1)) --net-host 127.0.0.1:"$join_port${NET_KEY:+#$NET_KEY}" & }
    # lastguest: the late guest starts up while the others race (the host's game is shut then, not listed) and waits in its games box until the game
    # is open again: its start-up (over 30 s) no longer comes after the race. Its wait for the listed game has the race's bound, not a step's
    elif [ "$mode" = lastguest ]; then
        await "every machine racing (mark:race_keys)" "$race_timeout" racing_everywhere || ok=0
        if [ "$ok" = 1 ]; then
            late_script="${client//mark:game_listed:$step_timeout/mark:game_listed:$race_timeout}"
            machines="$machines $late"
            run "$late" "$late_script,$(wait_for mark:screen=central "$step_timeout")" $((port + clients + 1)) --net-host 127.0.0.1:"$join_port${NET_KEY:+#$NET_KEY}" &
        fi
    fi
    [ "$ok" = 1 ] && { await "the host's game open again (mark:net_reopen)" "$reopen_timeout" reopened || ok=0; }
    if [ "$ok" = 1 ] && [ -z "${LATE_EARLY:-}" ] && [ "$mode" != lastguest ]; then
        machines="$machines $late"
        run "$late" "$client,$(wait_for mark:screen=central "$step_timeout")" $((port + clients + 1)) --net-host 127.0.0.1:"$join_port${NET_KEY:+#$NET_KEY}" &
    fi
fi
case $mode in
guestkill) [ "$ok" = 1 ] && { await "every machine racing (mark:race_keys)" "$race_timeout" racing_everywhere && { sleep 10; signal_children KILL "$(cat "$out/client/pid")"; } || ok=0; } ;;
hostclose | hostkill) [ "$ok" = 1 ] && { await "every machine racing (mark:race_keys)" "$race_timeout" racing_everywhere && { [ "$hostwin" = 1 ] || host_gone; } || ok=0; } ;;
esac
[ "$ok" = 1 ] && { await "the race to end on every machine" "$overall" done_all || ok=0; }

# the verdicts count the lines each machine logged up to here (its complete lines, as log.done): stopping them makes more, a guest's goodbye
# heard by the host while it waits for its guests to go (mark:net_others=, mark:banner=, mark:seats=), which no check is about
for m in $machines; do
    f="$out/$m/log" n=0
    [ -f "$f" ] && n=$(($(wc -l < "$f")))
    if [ "$n" -gt 0 ]; then head -n "$n" "$f" > "$out/$m/log.done"; else : > "$out/$m/log.done"; fi   # BSD head takes no -n 0
done
counted=log.done
# stop what is still running (a finished race leaves the machines on the results screen)
stop_machines
wait

fail=0
[ "$ok" = 1 ] || { echo "FAIL: stopped at: $failed_step"; fail=1; }
for name in $machines; do
    rc=$(cat "$out/$name/rc")
    ends=$(logged mark:race_over "$name")
    verdict=PASS
    why_not=""
    if [ -n "${EXPECT_CARS:-}" ] && [ "$(logged "mark:race_cars=$EXPECT_CARS" "$name")" -lt 1 ]; then
        verdict=FAIL; why_not="$name did not race $EXPECT_CARS cars; its marks: $(logged_marks mark:race_cars= "$name")"
    fi
    case $mode in
    finish | continue) [ "$ends" -ge "$races" ] || verdict=FAIL ;;
    setup)    [ "$ends" -ge 1 ] || verdict=FAIL   # the client's panel was up when the host's start took it away
              [ "$name" = host ] || [ "$(logged mark:net_setup=taken "$name")" -ge 1 ] || verdict=FAIL ;;
    warrior)  [ "$ends" -ge "$races" ] || verdict=FAIL   # WARRIOR_RACE=0: no race to end
              # the client's arrows: the Warrior (car 11) reached, or gone past (back to car 0), as the host's setting says
              if [ "$name" != host ]; then
                  reached=$(logged mark:car=11 "$name")
                  if [ "${WARRIOR_EXPECT:-yes}" = yes ]; then [ "$reached" -ge 1 ] || { verdict=FAIL; why_not="$name never logged mark:car=11 (the Warrior was not reached); its car marks: $(logged_marks mark:car= "$name")"; }
                  elif [ "$reached" != 0 ]; then verdict=FAIL; why_not="$name reached the Warrior (mark:car=11) though the host has it off; its car marks: $(logged_marks mark:car= "$name")"
                  elif [ "$(logged mark:car=0 "$name")" -lt 1 ]; then verdict=FAIL; why_not="$name never logged mark:car=0 (the arrows did not go past the last car); its car marks: $(logged_marks mark:car= "$name")"; fi
              fi ;;
    quit*)    [ "$ends" -ge 1 ] && [ "$rc" = 0 ] || verdict=FAIL ;;
    stay)     [ "$ends" -ge 1 ] || verdict=FAIL
              # back at Game Mode between Control Central and the race's end: that machine was dropped (the demo races that follow log race_over too)
              awk '/^mark:screen=central/ { in_game = 1 } /^mark:race_over/ { exit } in_game && /^mark:screen=game_mode/ { exit 1 }' "$out/$name/log.done" || verdict=FAIL ;;
    leavecentral)
              # the leaver goes one level up, to Multiplayer, saying nothing; the others: a guest whose host left is told so (and goes there too), a host
              # whose guest left stays in Control Central. Game Mode is not shown by anyone after Control Central.
              leaver=${ASKER:-client}
              [ "$ends" = 0 ] || verdict=FAIL
              if [ "$name" = "$leaver" ]; then
                  [ "$(logged mark:net_back=exit "$name")" = 1 ] && [ "$(logged mark:net_back= "$name")" = 1 ] || verdict=FAIL
              elif [ "$leaver" = host ]; then
                  [ "$(logged mark:net_back=closed "$name")" = 1 ] || verdict=FAIL
              else
                  [ "$(logged mark:net_back= "$name")" = 0 ] || verdict=FAIL
                  # the guest left and joined again: the host's seats, from its real bitmap, were one each time (a seat of the one who left still held would make two)
                  [ "$(logged mark:seats=1 host)" -ge 2 ] && [ "$(logged mark:seats=2 host)" = 0 ] || verdict=FAIL
              fi
              ! awk '/^mark:screen=central/ { in_game = 1 } in_game && /^mark:screen=game_mode/ { found = 1 } END { exit !found }' "$out/$name/log.done" || verdict=FAIL ;;
    kick)     # the host puts its guest out of the lobby: the guest goes one level up, to Multiplayer, saying nothing (it was Game Mode); the host stays
              [ "$ends" = 0 ] || verdict=FAIL
              if [ "$name" = host ]; then want=0; else want=1; [ "$(logged mark:net_back=kicked "$name")" = 1 ] || verdict=FAIL; fi
              [ "$(logged mark:net_back= "$name")" = "$want" ] || verdict=FAIL
              ! awk '/^mark:screen=central/ { in_game = 1 } in_game && /^mark:screen=game_mode/ { found = 1 } END { exit !found }' "$out/$name/log.done" || verdict=FAIL ;;
    refused)  [ "$ends" = 0 ] || verdict=FAIL
              [ "$name" = host ] || [ "$(logged "$told" "$name")" -ge 1 ] || verdict=FAIL ;;
    lostjoin)
              # the killed client says nothing; the host and the guest that stayed are told who was lost; the host then takes joins again although a guest was lost, and the
              # seat of the lost one is gone from its bitmap: the late guest makes two seats (the one that stayed and itself), not three
              if [ "$name" = host ]; then
                  [ "$(logged mark:net_reopen host)" = 1 ] && [ "$(logged "mark:joined=$humans" host)" -ge 1 ] || verdict=FAIL
                  # never three: the lost guest's seat was freed. Not exactly two yet: the staying guest's seat can age out in the reopened lobby (follow-up)
                  last_seats=$(grep -a '^mark:seats=' "$out/host/log.done" | tail -n 1 | sed 's/^mark:seats=//')
                  [ -n "$last_seats" ] && [ "$last_seats" -le "$clients" ] || verdict=FAIL
                  grep -aq "^tnfs net: the seat of the guest in slot .* is free" "$out/host/log.done" || verdict=FAIL
                  [ "$(logged mark:net_others= host)" = 1 ] && grep -aq "^mark:net_others=.*connection lost\." "$out/host/log.done" || verdict=FAIL
              fi
              [ "$name" != "$late" ] || [ "$(logged mark:screen=central "$late")" -ge 1 ] || verdict=FAIL
              [ "$name" = client ] || [ "$name" = "$late" ] || [ "$(logged mark:net_back= "$name")" = 0 ] || verdict=FAIL ;;   # the late guest is told the game closed once the host is done: it is where it should be by then
    joinafter)
              [ "$(logged mark:net_reopen host)" = 1 ] && [ "$(logged "mark:joined=$humans" host)" -ge 1 ] || verdict=FAIL
              [ "$name" != client2 ] || [ "$(logged mark:screen=central client2)" -ge 1 ] || verdict=FAIL
              # as lastguest: the late guest sits in Central until the host quits, and the host's goodbye then sends it back ("closed", once, after Central): whether that comes
              # before the run stops it depends on the load (a loaded Mac, 2026-12-07), so that is allowed for it, any other way back is not; nobody else is sent back
              if [ "$name" = client2 ]; then
                  [ "$(logged mark:net_back= client2)" = 0 ] || { [ "$(logged mark:net_back=closed client2)" = 1 ] && [ "$(logged mark:net_back= client2)" = 1 ] &&
                      awk '/^mark:screen=central/ { c = 1 } c && /^mark:net_back=closed/ { f = 1 } END { exit !f }' "$out/client2/log.done"; } || verdict=FAIL
              else
                  [ "$(logged mark:net_back= "$name")" = 0 ] || verdict=FAIL
              fi ;;
    lastguest)
              # the quitting client is told as in pausequit; the host is not sent to Game Mode but reopens its game; the second client joins it
              case $name in
              client) [ "$(logged mark:net_back=left client)" = 1 ] && [ "$rc" = 0 ] || verdict=FAIL ;;
              host) [ "$(logged "${ALONE_BANNER:-mark:banner=Player left. Others}" host)" = 1 ] && [ "$(logged "mark:banner=Connection Terminated" host)" = 0 ] || verdict=FAIL   # the host is told who went and that others can join
                    [ "$(logged mark:net_reopen host)" = 1 ] && [ "$(logged mark:net_back= host)" = 0 ] || verdict=FAIL
                    [ "$(logged mark:joined=2 host)" -ge 1 ] || verdict=FAIL
                    ! awk '/^mark:net_reopen/ { r = 1 } r && /^mark:screen=game_mode/ { f = 1 } END { exit !f }' "$out/host/log.done" || verdict=FAIL ;;
              # the late guest sits in Central until the host quits, and the host's goodbye then sends it back ("closed"): whether that comes before the walk ends depends on the load, so a "closed" is allowed, any other way back is not
              client2) [ "$(logged mark:screen=central client2)" -ge 1 ] && [ "$(logged mark:net_back= client2)" = "$(logged mark:net_back=closed client2)" ] || verdict=FAIL ;;
              esac
              ! grep -qa "bad TNFS_INPUT_SCRIPT" "$out/$name/log" || verdict=FAIL ;;
    guestkill)
              # the killed client says nothing (one that closed its window left by the normal exit); the others are told once who was lost
              if [ "$closing" = 1 ] && [ "$name" = client ]; then [ "$rc" = 0 ] && grep -aq '^exit: clean' "$out/$name/mods/user/logs/spirited-drive.log" && [ "$(logged mark:yes_no "$name")" = 0 ] || verdict=FAIL; fi
              if [ "$name" != client ]; then
                  [ "$(logged mark:net_others= "$name")" = 1 ] && grep -aq "^mark:net_others=.*$([ "$name" = host ] && [ "$closing" != 1 ] && echo "connection lost." || echo "left the race.")" "$out/$name/log.done" || verdict=FAIL
                  [ "$ends" -ge 1 ] || verdict=FAIL
                  # a machine that stayed never gives a peer up (mark:net_lost): the lost guest is stood in for, and the race runs on for the others to its end
                  [ "$(logged mark:net_lost "$name")" = 0 ] || verdict=FAIL
              fi ;;
    pausequit | hostclose | hostkill)
              # who is told: the one who quit, or every client of a host gone; nobody else is sent to the Multiplayer screen
              expect=0
              if [ "$name" = client ] || { [ "$mode" != pausequit ] && [ "$name" != host ]; }; then expect=1; fi
              [ "$(logged mark:net_back= "$name")" = "$expect" ] || verdict=FAIL
              if [ "$expect" = 1 ]; then [ "$(logged "mark:net_back=$why" "$name")" = 1 ] && [ "$rc" = 0 ] || verdict=FAIL; fi
              [ "$mode" = hostclose ] && [ "$name" = host ] && [ "$rc" != 0 ] && verdict=FAIL
              [ "$mode" = pausequit ] && [ "$name" != client ] && [ "$ends" -lt 1 ] && verdict=FAIL
              # told once: Game Mode afterwards does not say it again
              ! awk '/^mark:net_back=/ { back = 1 } back && /^mark:banner=Connection Terminated/ { found = 1 } END { exit !found }' "$out/$name/log.done" || verdict=FAIL
              ! grep -qa "bad TNFS_INPUT_SCRIPT" "$out/$name/log" || verdict=FAIL ;;
    esac
    grep -qaE "ERROR: AddressSanitizer|runtime error:" "$out/$name/log" && verdict=FAIL
    [ "$rc" = 3 ] && verdict=FAIL
    # STALL: the stalled machine held its loop (no machine may give its race up for it: the check below)
    [ -z "${STALL:-}" ] || [ "$name" != "$STALL" ] || [ "$(logged "net: stalled" "$name")" = 1 ] || { verdict=FAIL; why_not="${why_not:+$why_not; }$name never logged its stall (net: stalled)"; }
    # a machine that races on must not give a race up while it runs (the game's "net: race given up:" line between mark:race_start and mark:race_over): such a race ends at
    # once and still logs its "race over", which the checks above take as a race run. Not checked: the machine whose leaving the mode makes (the first client of
    # pausequit, lastguest, guestkill and lostjoin, every client of a host closed or killed) and a host whose only guest leaves (pausequit, lastguest)
    leaves=0
    case $mode in
    pausequit | lastguest) [ "$name" = client ] || { [ "$name" = host ] && [ "$clients" = 1 ]; } && leaves=1 ;;
    guestkill | lostjoin) [ "$name" = client ] && leaves=1 ;;
    hostclose | hostkill) [ "$name" = host ] || leaves=1 ;;
    esac
    if [ "$leaves" = 0 ]; then
        cut_short=$(awk '/^mark:race_start/ { racing = 1 } /^mark:race_over/ { racing = 0 } racing && /^net: race given up/ { print; exit }' "$out/$name/log" 2>/dev/null || true)
        [ -z "$cut_short" ] || { verdict=FAIL; why_not="${why_not:+$why_not; }$name gave its race up while racing (${cut_short#net: })"; }
    fi
    # a machine that gave its peer up (mark:net_lost: IDLE_LOST under load) ends its race cut off, and its "race over" line differs: only then is it not compared with the host's
    [ -n "$why" ] || [ "$name" = client2 ] || [ "$mode$name" = guestkillclient ] || [ "$mode$name" = lostjoinclient ] || [ "$name" = "$late" ] || [ "$(logged mark:net_lost "$name")" -ge 1 ] || [ "$(logged mark:net_lost host)" -ge 1 ] || [ "$(grep -a "race over" "$out/$name/log.done")" = "$(grep -a "race over" "$out/host/log.done")" ] || verdict=FAIL
    [ "$verdict" = PASS ] || fail=1
    echo "$name: $verdict (races ended $ends, rc $rc)"
    [ -z "$why_not" ] || { echo "FAIL: $why_not"; echo "GATE-LOG: link_loopback $mode: $why_not"; }
done
# the invitation key is never logged, by any machine
if [ -n "${NET_KEY:-}" ] && grep -rqaF -- "$NET_KEY" "$out"/*/log 2>/dev/null; then
    echo "FAIL: the key is in a log: $(grep -rlaF -- "$NET_KEY" "$out"/*/log | tr '\n' ' ')"
    fail=1
fi
grep -a "race over" "$out/host/log" || true
if [ "$fail" != 0 ]; then
    # what a failure on a loaded machine needs to be explained afterwards: the last of every machine's log, what else holds these ports
    # or runs a game, and the load (a game of another worktree joining this host shows in its logs and here)
    echo "--- failure report ($(date '+%F %T'), ports $port..$((port + humans - 1)))"
    for name in $machines; do
        echo "--- $name: last 20 log lines"
        tail -n 20 "$out/$name/log" 2>/dev/null | cut -c1-200 | sed 's/^/    /' || true
    done
    echo "--- this run's machines still running (pid, command)"
    for name in $machines; do
        # shellcheck disable=SC2046
        pids_show "$(cat "$out/$name/pid" 2>/dev/null)" $(pids_children "$(cat "$out/$name/pid" 2>/dev/null || echo 0)") | cut -c1-200 | sed 's/^/    /' || true
    done
    if command -v lsof >/dev/null 2>&1; then
        echo "--- UDP sockets on ports $port..$((port + humans - 1)) (lsof)"
        for i in $(seq 0 $((humans - 1))); do lsof -nP -iUDP:$((port + i)) 2>/dev/null | sed 's/^/    /' || true; done
    fi
    echo "--- load: $(uptime)"
    echo "GATE-LOG: link_loopback $mode: children signalled (signal:count)${kill_note:- none}"
    # each machine's last script lines and marks (the script's own words and the game's marks: names of screens and events, no game data), one GATE-LOG line each: where it stopped and what it had seen last
    for name in $machines; do
        last=$(grep -a '^input script: step\|^mark:' "$out/$name/log" 2>/dev/null | tail -n 5 | sed 's/^input script: //; s/$/ \/ /' | tr -d '\n' || true)   # set -e with pipefail: a log with nothing to match must not end the report here
        echo "GATE-LOG: link_loopback $mode: $name last lines ${last:-none}"
        nets=$(grep -a '^net' "$out/$name/log" 2>/dev/null | tail -n 5 | sed 's/$/ \/ /' | tr -d '\n' || true)
        echo "GATE-LOG: link_loopback $mode: $name net lines ${nets:-none}"
        # why the machine gave a race up when it did (the game's "net: race given up:" lines; a peer idle too long shows as mark:net_lost)
        gaveup=$(grep -a '^net: race given up\|^mark:net_lost' "$out/$name/log" 2>/dev/null | tail -n 3 | sed 's/$/ \/ /' | tr -d '\n' || true)
        echo "GATE-LOG: link_loopback $mode: $name gave up ${gaveup:-never}"
        # how the machine ended: its own "exit:" line (a fixed word of the game's, "exit: clean" on a quit that ran its shutdown), and the status this script read for it: `wait` on the pid in $out/$name/pid,
        # which is the `timeout` that started the game, and timeout returns its child's status (124 when it timed it out): not the status of whatever signalled the game
        exitl=$(grep -a '^exit:' "$out/$name/log" 2>/dev/null | tail -n 1)
        echo "GATE-LOG: link_loopback $mode: $name status $(cat "$out/$name/rc" 2>/dev/null || echo none) is timeout's (pid $(cat "$out/$name/pid" 2>/dev/null || echo none)), game log ${exitl:-has no exit line}"
    done
fi
echo "logs: $out"
exit $fail
