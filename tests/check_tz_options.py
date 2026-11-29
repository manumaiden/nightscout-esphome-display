"""The time zone labels in firmware/tz.h must be exactly the select options in firmware/common.yaml."""
import re
from pathlib import Path

root = Path(__file__).resolve().parent.parent / "firmware"
labels = re.findall(r'^\s*\{"([^"]+)", \{', (root / "tz.h").read_text(), re.M)
block = re.search(r"id: time_zone.*?options:\n(.*?)\n\s*initial_option", (root / "common.yaml").read_text(), re.S)
options = re.findall(r'^\s*- "([^"]+)"', block.group(1), re.M)
assert labels and labels == options, (labels, options)
print("OK", len(labels), "time zones")
