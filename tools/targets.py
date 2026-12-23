"""SmartThing board names and read-only firmware identification."""

DISPLAYS = {
    b"DISPLAY V1": "Waveshare AMOLED 1.8 V1",
    b"DISPLAY V2": "Waveshare AMOLED 1.8 V2",
    b"DISPLAY CROWPANEL": "CrowPanel E-Paper 5.79",
}
TARGETS = {
    "waveshare": (b"DISPLAY V1", b"DISPLAY V2"),
    "crowpanel": (b"DISPLAY CROWPANEL",),
}


def verify_display(display, target):
    if display not in DISPLAYS:
        raise SystemExit("Check the display and restart the board.")
    if target and display not in TARGETS[target]:
        raise SystemExit(
            f"Target mismatch. Requested {target}, detected {DISPLAYS[display]}. "
            "Check the USB port."
        )
