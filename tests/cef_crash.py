"""On a disposable runner only, report assertions from a failed local-page run."""
import os
from pathlib import Path
import re

directory = Path(os.environ["LOCALAPPDATA"])/"MBRunnerTest"
dumps = list(directory.rglob("*.dmp"))
print("Local CEF crash reports:", len(dumps))
messages = set()
for dump in dumps:
    data = dump.read_bytes()
    for match in re.finditer(rb"(?:[\w.-]+\.(?:cc|h|cpp):[0-9]+[:\]]|[Dd]?[Cc][Hh][Ee][Cc][Kk] failed:|Fatal error in|FATAL:)[ -~]{1,360}", data):
        messages.add(match[0])
for message in sorted(messages)[:35]:
    print("CEF assertion:", ascii(message))
