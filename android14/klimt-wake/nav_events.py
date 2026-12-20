"""Check one physical navigation key on one pre-identified getevent node."""

import sys

CODES = {"HOME": "0066", "BACK": "009e", "APP_SWITCH": "0244"}


def verify(name, lines):
    code = CODES[name]
    remaining = ["00000001", "00000000"]
    synced = False
    for line in lines:
        fields = line.lower().split()
        if len(fields) != 3:
            raise ValueError("expected numeric getevent from one node")
        event, key, value = fields
        if event == "0000":
            if (key, value) != ("0000", "00000000"):
                raise ValueError("lost events or unexpected sync")
            synced = True
        elif event == "0004" and key == "0004":  # MSC_SCAN
            continue
        elif event == "0001":
            if not remaining or key != code or value != remaining[0]:
                raise ValueError("wrong, overlapping or repeated key")
            if len(remaining) == 1 and not synced:
                raise ValueError("missing sync after press")
            remaining.pop(0)
            synced = False
        else:
            raise ValueError("unexpected input device or event")
    if remaining or not synced:
        raise ValueError("missing complete press and release")


if __name__ == "__main__":
    if len(sys.argv) != 2 or sys.argv[1] not in CODES:
        sys.exit("usage: nav_events.py HOME|BACK|APP_SWITCH < single-node-stream")
    verify(sys.argv[1], sys.stdin)
    print("PASS one press and release", sys.argv[1])
