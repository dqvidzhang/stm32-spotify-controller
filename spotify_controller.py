"""Control Windows media and send Spotify track text to an STM32 LCD."""

import asyncio
import ctypes
import sys
import time
import unicodedata

import serial
from serial.tools import list_ports
from winrt.windows.media.control import (
    GlobalSystemMediaTransportControlsSessionManager as MediaManager,
)

VK_MEDIA_NEXT_TRACK = 0xB0
VK_MEDIA_PREV_TRACK = 0xB1
VK_MEDIA_PLAY_PAUSE = 0xB3
VK_VOLUME_UP = 0xAF
VK_VOLUME_DOWN = 0xAE
KEYEVENTF_KEYUP = 0x0002

COMMAND_KEYS = {
    "PLAY_PAUSE": VK_MEDIA_PLAY_PAUSE,
    "NEXT": VK_MEDIA_NEXT_TRACK,
    "PREVIOUS": VK_MEDIA_PREV_TRACK,
    "VOLUME_UP": VK_VOLUME_UP,
    "VOLUME_DOWN": VK_VOLUME_DOWN,
}


def press_media_key(virtual_key: int) -> None:
    ctypes.windll.user32.keybd_event(virtual_key, 0, 0, 0)
    time.sleep(0.03)
    ctypes.windll.user32.keybd_event(virtual_key, 0, KEYEVENTF_KEYUP, 0)


def lcd_text(text: str) -> str:
    normalized = unicodedata.normalize("NFKD", text or "")
    ascii_text = normalized.encode("ascii", errors="replace").decode("ascii")
    return ascii_text.replace("|", "/").replace("\r", " ").replace("\n", " ")[:63]


def find_nucleo_port() -> str:
    ports = list(list_ports.comports())
    likely = [
        port.device for port in ports
        if "STLink" in port.description
        or "ST-LINK" in port.description
        or "STMicroelectronics" in (port.manufacturer or "")
    ]
    if len(likely) == 1:
        return likely[0]
    print("Available serial ports:")
    for port in ports:
        print(f"  {port.device}: {port.description}")
    raise SystemExit("Run: py spotify_controller.py COMx")


def spotify_session(manager):
    for session in manager.get_sessions():
        if "spotify" in session.source_app_user_model_id.lower():
            return session
    return manager.get_current_session()


async def current_track(manager) -> tuple[str, str]:
    session = spotify_session(manager)
    if session is None:
        return "No media session", "Open Spotify"
    properties = await session.try_get_media_properties_async()
    title = lcd_text(properties.title) or "Unknown title"
    artist = lcd_text(properties.artist) or "Unknown artist"
    return title, artist


async def run_controller(port: str) -> None:
    manager = await MediaManager.request_async()
    last_track = None
    next_metadata_check = 0.0
    incoming = bytearray()
    print(f"Listening to {port} at 115200 baud. Press Ctrl+C to stop.")

    with serial.Serial(port, 115200, timeout=0) as connection:
        await asyncio.sleep(1)
        connection.reset_input_buffer()
        while True:
            if connection.in_waiting:
                incoming.extend(connection.read(connection.in_waiting))

            while b"\n" in incoming:
                raw_command, _, incoming = incoming.partition(b"\n")
                command = raw_command.decode("ascii", errors="ignore").strip()
                virtual_key = COMMAND_KEYS.get(command)
                if virtual_key is not None:
                    print(command)
                    press_media_key(virtual_key)

            now = time.monotonic()
            if now >= next_metadata_check:
                next_metadata_check = now + 1.0
                try:
                    track = await current_track(manager)
                except Exception as error:
                    print(f"Could not read media information: {error}")
                    track = ("Media unavailable", "Check Spotify")
                if track != last_track:
                    title, artist = track
                    message = f"TRACK|{title}|{artist}\n"
                    connection.write(message.encode("ascii", errors="replace"))
                    print(f"LCD: {title} - {artist}")
                    last_track = track

            await asyncio.sleep(0.02)


def main() -> None:
    port = sys.argv[1] if len(sys.argv) > 1 else find_nucleo_port()
    asyncio.run(run_controller(port))


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nStopped.")
    except serial.SerialException as error:
        raise SystemExit(f"Serial connection failed: {error}") from error
