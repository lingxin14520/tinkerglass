# Screen Cast

The drone's video on a PC, over USB or the network (Wi-Fi, through the Network mod), from one of two sources:

- **liveview** (default): the stream the goggles already encode for the phone app: the drone's
  video composited with the OSD, H.264 1920x1080, taken from DJI's media data service and
  forwarded unchanged. Nothing is captured or encoded by us. If it cannot start (other firmware,
  no frames within 4 s), the PC shows why.
- **drone**: the camera picture alone, without OSD, menus or picture-in-picture, as raw NV12
  frames (1440x1080 from the O3 and O4 air units; the size is whatever the decoder produces). The goggles
  decode the radio stream for the display; the bridge takes the decoded frames from that
  decoder's media data channel (`zv900_liveview_pigeon_chn`; `liveview_wlvdec_chn` gave no
  frames). There is no encoder in this path, so it is raw: the source runs at about 50 fps, which
  USB 2.0 cannot carry at full size (about 10 fps, 170 to 190 Mbit/s); the default 720x540 at 30 fps
  is about 125 Mbit/s and arrives with about 30 ms of delay. The bridge keeps only the newest
  frame when the PC is behind.

## Use

```sh
tg screencast                       # the liveview in an ffplay window (needs ffmpeg)
tg screencast --source=drone        # the camera picture, no OSD, raw NV12 in ffplay
tg screencast --source=drone --scale=1 --fps=10   # 1440x1080, what USB 2.0 carries of it
tg screencast --source=drone --out=cam.nv12       # record; play with: ffplay -f rawvideo -pixel_format nv12 -video_size 720x540 cam.nv12
tg screencast --tcp=7878            # serve 127.0.0.1:7878 to players (OBS, ffplay)
tg screencast --out=lv.h264         # record; play with: ffplay -f h264 lv.h264
tg screencast --stdout | ffmpeg -f h264 -i - -c copy lv.mp4
tg screencast stop                  # as the menu's Stop Screen Cast and network
```

Or the Screen Cast panel in the web app (format "H.264 liveview", the default; "Drone camera"
is shown with a canvas conversion of the NV12 frames). The liveview decodes with WebCodecs, so
it needs a browser that has them, e.g. Chrome or Edge, and says so when it does not. Both start
the bridge through the control link (control 0), so the goggles must be in the tinkerglass USB
mode with the mods running; ADB is not needed. More → Screen Cast on the goggles starts the
bridge too: a PC then has 30 s to connect.

`--tcp` listens on 127.0.0.1 only, but every program and every user account on this computer
that connects to the port gets the video; on a shared computer use ffplay, `--out` or `--stdout`.

`--source=drone` takes `--scale` (1: 1440x1080, 2: 720x540, the default, 4: 360x270) and `--fps`
(default 30, 1 to `limits.screencast_fps_max`, at most the source's rate); the bridge answers
INFO only after the first frame is in, so it carries the real size, and ends the session with
"no video within 3 s" when neither channel delivers (drone off, no link).

`--source=liveview` takes neither: the stream has the size and rate the goggles encode it at,
and `tg screencast` refuses `--scale` and `--fps` with it. It is a
plain H.264 stream (High profile, IDR every 30 frames, SPS/PPS in front of every IDR), so any
player takes it; the first frame the PC gets is an IDR frame. The PC sees no gap inside a GOP:
when it reads too slowly the bridge drops what is queued and resumes at the next IDR frame
(under a second) instead of sending broken pictures.

The PC sends its choices in its HELO; the mod's settings (below) are for the network side.

## Stream health

Every second the bridge sends a `STAT` record (frames the source made, sent and dropped, queue
depth, bytes, smallest and largest frame, key frames, mean delay from a frame's stamp to the end
of its write to USB or TCP, longest write). The PC adds what only it knows: frames received and shown,
Mbit/s of video and of all reads, frame sizes, key-frame interval, frames its decoder
skipped, the decoder queue, and a latency estimate (the bridge's stamp to the picture on the
page; the offset between the two clocks comes from PING/PONG round trips, the shortest one
wins; the encoder's own delay and the display's are not included). The panel shows it with two
sparklines and one of five states: connecting, waiting (for a key frame), live, stalled (no
frame for 1 s), ended (with the reason). `tg screencast` prints the same as one line every 5 s.
The logic is [web/health.ts](web/health.ts), tested in `test/health.test.ts`; `test/cast.test.ts`
runs a whole session against a recorded stream (`web/replay.ts`), which is also what the web
app's `?demo=cast` plays (docs/dev.md).

## Encoder settings

None. The liveview's bitrate (20 Mbit/s cap), key-frame interval (30), frame rate and size are
DJI's encoder's (VC8000E in `dji_media_server`), configured when its pipeline starts. The
encoder component can change its bitrate and IDR period while running, but only its owner, inside
`dji_media_server`, can ask it: no binder, DUML or property interface reaches it from another
process, and changing the pipeline file is a write to `/system`. This mod offers no control for
them rather than a fake one.

## How it works

- **The bridge** connects only once a PC has said HELO and disconnects when the PC goes. It
  takes the USB video interface through `device/lib/usbvideo` (shared with PC Display), which
  holds `run/video.lock`: one program at a time. A newer Screen Cast bridge replaces an older
  one: it signals the holder only after checking that the pid and start time written in the lock
  name a live process running the Screen Cast bridge binary, so a stale or reused pid is never
  signalled. While PC Display has the interface the bridge exits with "the USB video interface
  is in use by pcdisplay (pid N, start T): close it first", and the PC shows that line.
- **The liveview source** (`bridge/liveview.c`) subscribes to the media data channel of the phone
  app's liveview (`zv900_app_liveview_chn`, registration values under `liveview` in
  `contract/device.json`) through DJI's own client libraries, loaded at run time from
  `/system/lib64`. `dji_media_server` already encodes that stream whenever the liveview runs, so
  there is no toggle and no cost to it when nobody listens; the bridge subscribes only once a PC
  has said HELO and unsubscribes when it leaves. It reads, never writes: no file of DJI's is
  touched, the pipeline is not restarted, and the phone-app share is not switched. The library
  may refuse or change on another firmware: the session then ends with the reason (library or
  symbol missing, channel unavailable, service died).
- **The drone source** (`bridge/drone.c`, registration under `liveview_clean`; the shared client loading is
  `bridge/mdc.c`) subscribes like the liveview source but to a channel of `duss_frame_buffer`s. It
  maps each frame, copies the planes out (every `--scale`th pixel, only as often as `--fps`) and
  unmaps inside the callback, because the library releases the buffer when the callback returns.
  It tries `liveview_wlvdec_chn` and then `zv900_liveview_pigeon_chn`, 3 s each, and logs the first
  frame's format, size, strides and plane count to the bridge log. The session ends with the
  reason on a missing library or symbol, an unavailable channel, no frame (no link), a changed
  frame size, or the service dying.

## Over the network

The link is the [Network mod](../network/README.md)'s (Screen Cast requires it). When its link is
up, or its mode is `ap` or `join`, the menu entry asks it for the link (`network up`, which waits
for the address) and serves the same protocol as over USB (the wire format below, no new records)
on TCP port `port` (47800) of the link's address instead of the USB interface. Choosing the menu
entry again stops the bridge. After 30 minutes without a casting PC or a discovery request on the
link the bridge exits. `tg screencast` without `--host` or `--discover` always starts the bridge
for USB (`usb`). The settings `port`, `discovery`, `discovery_port` and `leave_up` are live: a
running bridge reads them again each second and moves, opens or closes its listeners (sessions
already open go on).

When the bridge stops, a link that was already up is never taken down. A link it brought up itself
follows `leave_up`: `auto` (the default) leaves a joined network up and takes a hotspot down, `on`
leaves it, `off` takes it down; and only while that link is still the one it got (`network down
--holder=`): a link the user took down and brought up again meanwhile stays up. The second menu
entry, **Stop Screen Cast and network** (also
`tg screencast stop`), runs `screencast_bridge stop`: a running bridge is asked to exit (it ends its
streams and releases DJI's channels), then `network down` runs, whether or not Screen
Cast brought the link up. It starts nothing. `tg stop` ends Screen Cast and the link too (tgd stops
every app started from the menu, and the network mod's holder takes the link down on SIGTERM), but it
also stops all mods and restarts DJI's UI (1 to 2 s of no picture in the goggles): not for use in flight.

```sh
tg network --mode=ap --psk='a long passphrase'     # or --mode=join --ssid=home --psk='…'
# then More → Screen Cast on the goggles, and on the PC:
tg screencast --host=192.168.4.1                    # ap, once the PC has joined the hotspot
tg screencast --discover                            # ap or join: finds the goggles
tg config screencast leave_up=on                    # keep a link Screen Cast brought up
```

The web app's panel cannot play the TCP stream (a browser opens no raw TCP or UDP connections) and
always uses USB; `tg screencast` receives it (ffplay, `--tcp` for OBS, `--out` to record), and an
app on the network can use the HTTP API (below).

- **Discovery**: while it runs the bridge answers a UDP datagram `TGD?` on `discovery_port`
  (47801, `discovery`) with `TGD! <ipv4> <port>\n`, the address of the interface the request
  arrived on. The PC sends it to each interface's directed broadcast and to 192.168.4.1, every
  250 ms. In `join` mode the goggles' Wi-Fi chip (Unisoc `sprdwl`) sleeps between frames
  addressed to it and then drops broadcasts (`iw ... set power_save off` does not change that; on
  hardware an idle bridge received nothing for over a minute while unicast still worked). So after
  1 s without an answer the PC sends the request to each address of its networks of up to 1024
  addresses (/22), nearest to its own first, 160 a second; a frame to the goggles' own address
  wakes the chip. That takes up to about 9 s on a /22; `--host=ADDRESS` skips it. A
  `discovery_port` other than 47801 needs `--discover --discovery-port=PORT`. The PC takes only a
  reply whose address is the one it came from, so a responder cannot point it at another host.
- **Raw NV12 is limited**: 720x540 at 30 fps is about 125 Mbit/s, which Wi-Fi 4 does not carry.
  Over the network the bridge refuses `--scale=1` and `--scale=2` with "NV12 over the network
  needs --scale=4" (360x270, about 31 Mbit/s). The H.264 liveview (20 Mbit/s at most) is the default.
- **Security**: the stream, the HTTP API and `POST /control` have no authentication or
  encryption. Anyone on the network can watch or stop the bridge. Change the
  hotspot's default password, or use `join` on a network you trust.
  The listeners and discovery serve only the Network mod's link, not other interfaces of the goggles.
- **One stream at a time**, across every way of watching: a second HTTP client, or a PC running `tg screencast`
  while an HTTP client watches, is refused with "another PC is already casting: one at a time" (a lock in the run
  directory). Each connection, `/status` and `/ping` included, is a process of its own; at most 4 run at once.
- **Ownership is lost on a crash**: the Network mod has a link up and its holder running before the
  bridge reads `changed=1`. A bridge killed in that window (or later, by SIGKILL) never releases
  the link, and the next bridge sees it as already up (`changed=0`) and leaves it up when it stops:
  take it down with More → Network or `network down`.
- Host tests: `test/net.test.ts` (discovery and the listener), `test/net_client.test.ts` (the PC
  side), `test/net_ask.test.ts` (asking the Network mod for the link and its signal, and Screen
  Cast's own settings, against the network program).

### The control API

On the HTTP port (`http_port`, 47802) the bridge answers, to local-network addresses only
(loopback, 10/8, 172.16/12, 192.168/16 and 169.254/16; anything else is dropped), with no password:

- `GET /stream`: 200, no length, until either side closes: records of u32 length, u8 flags (bit 0 key, bit 1 HEVC;
  the liveview is H.264), u32 pts in ms of the bridge's clock, one Annex-B access unit; the first is an IDR frame.
  `?source=liveview` picks the source (an unknown id is a 400). The
  bridge sends over a 48 KiB socket buffer and drops units older than 100 ms until the next key frame.
- `GET /ping`: `{"us": the bridge's CLOCK_MONOTONIC}`, the clock of the `/stream` stamps, for latency measurement.
- `GET /status` (no-store JSON, answered while another viewer holds the stream) is schema 1, additive only:
  `schema`, `version`, `uptime_s`, `source`, `sources`, `codec` (`h264`), `width`, `height`, `fps`, `kbit_s` (the
  last second at the bridge's socket), `drops`, `stale_drops`, `write_ms_max`,
  `clients` (0 or 1), `busy` (a viewer or a PC holds the lock), `wifi` (the JSON `network signal` prints: `link`,
  `mode`, `band`, `channel`, `rssi_dbm`, `link_mbps`, `signal_error` and the band fields, sampled every 2 s while a
  client polls `/status`; older than 6 s it reads null with `signal_error`), `control` (true: the bridge serves
  `POST /control`). Numbers that are not known are `null`. In `join` the signal is the goggles' link to the router;
  in `ap` it would be the viewing client's own link, but the goggles' driver reports no signal per station there, so
  `rssi_dbm` is null with `signal_error` (mods/network/README.md).
- `POST /control` is the only POST the bridge takes, and `/control` takes nothing else (a prefetch or a link never
  stops anything). `POST /control?stop=1&network=down` ends every stream and the bridge (the same path as SIGTERM:
  listeners closed, session processes stopped, DJI's channels released), then takes the network mod's link down
  whatever `leave_up` says and whoever brought it up. `stop=1` alone leaves the link to `leave_up`. Answer
  `{"stopping":true,"network_down":…}` before it happens, so the client hears it while the link is still up; 400 with
  the reason for anything else.

The code is `bridge/http.c`, `bridge/status.c` and `bridge/control.c` (`test/http.test.ts`, `test/status.test.ts`,
`test/control.test.ts`). Set `http` to off to serve none of it on 47802.

## Wire format

In [bridge/bridge.h](bridge/bridge.h): length-prefixed records with a 4-byte tag. The PC sends
`HELO` (version, a random nonce, its choices), `PING` and `QUIT`; the bridge answers `INFO`
(echoing the nonce, the actual size and rate), then `FRAM` records (with the NV12 format, one frame: Y plane, then interleaved UV, `w*h*3/2` bytes; with the H264 format, `FRAM` is one Annex-B access unit of the liveview stream),
`PONG`, `STAT` (once a second), and `DONE` with the
reason the session ended. Bytes an earlier session left in the endpoints are skipped on both
sides: the bridge waits for a `HELO`, the PC for the `INFO` with its nonce
([web/wire.ts](web/wire.ts), tested in [test/wire.test.ts](test/wire.test.ts)).
