"""Local QMP commands for the diagnostic tablet and keyboard."""
import json
import select
import time


def send(tx, rx, name, **args):
    tx.write(json.dumps({"execute": name, "arguments": args}).encode() + b"\n")
    deadline = time.monotonic() + 5
    while time.monotonic() < deadline:
        if not select.select([rx], [], [], 5)[0]:
            break
        msg = json.loads(rx.readline())
        if "error" in msg:
            raise RuntimeError(msg["error"])
        if "return" in msg:
            return
    raise TimeoutError(name)


def gesture(tx, rx):
    for x, y, pressed in [(8192, 24576, True), (24576, 8192, None), (24576, 8192, False)]:
        events = [{"type": "abs", "data": {"axis": axis, "value": value}}
                  for axis, value in (("x", x), ("y", y))]
        if pressed is not None:
            events.append({"type": "btn", "data": {"button": "left", "down": pressed}})
        send(tx, rx, "input-send-event", events=events)
        time.sleep(.15)
    for pressed in (True, False):
        send(tx, rx, "input-send-event", events=[{
            "type": "key", "data": {"key": {"type": "qcode", "data": "h"}, "down": pressed}}])
        time.sleep(.15)


def validate_input(serial):
    """Check the guest's reports, independently of QMP accepting the requests."""
    expected = [
        "draw: a picture of 1125 x 2436 on the screen: surface 1, swap 1",
        "input: waiting for 5 records",
        "touch down finger 0 at 16384,49152",
        "touch move finger 0 at 49152,16384",
        "touch up finger 0 at 49152,16384",
        "button down home",
        "button up home",
        "draw: a picture of 1125 x 2436 on the screen: surface 2, swap 2",
    ]
    reports = [line.strip() for line in serial.splitlines()
               if line.startswith(("draw:", "input:", "touch ", "button "))]
    if reports != expected:
        raise ValueError(f"Unexpected input or display sequence: {reports}")
    return reports[2:7]
