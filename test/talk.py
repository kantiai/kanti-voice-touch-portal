"""talk.py PROGRAM: plays the part of Touch Portal on its port and sends the messages from its documentation. The workflow records the sound card."""
import json
import pathlib
import socket
import subprocess
import sys
import time

entry = json.load(open(pathlib.Path(__file__).parent.parent / "entry.tp"))
ids = [a["id"] for c in entry["categories"] for a in c["actions"]]
s = socket.create_server(("127.0.0.1", 12136))
s.settimeout(20)
p = subprocess.Popen([sys.argv[1]])
c, _ = s.accept()
lines = c.makefile("r", encoding="utf-8")
assert json.loads(lines.readline()) == {"type": "pair", "id": entry["id"]}


def send(m):
    c.sendall((json.dumps(m, ensure_ascii=send.plain) + "\n").encode())
    send.plain = not send.plain


send.plain = True
say = lambda text: send({"type": "action", "pluginId": entry["id"], "actionId": ids[0], "data": [{"id": "com.kantiai.voice.text", "value": text}]})
send({"type": "info", "sdkVersion": 13, "tpVersionString": "test", "settings": []})
say("Going live in one minute.")
time.sleep(4)
say('The caf\u00e9 says "hello", it\u2019s open. \U0001F600')
time.sleep(5)
say("This is a long sentence that nobody will hear to its end, because the stop button is pressed very soon after it begins.")
time.sleep(1.5)
send({"type": "action", "pluginId": entry["id"], "actionId": ids[1], "data": []})
time.sleep(3)
say("")
say("Still here.")
time.sleep(3)
assert p.poll() is None
c.sendall(b'{"type":"closePlugin","pluginId":"com.kantiai.voice"}\n')
assert p.wait(5) == 0
print("messages: PASS")
