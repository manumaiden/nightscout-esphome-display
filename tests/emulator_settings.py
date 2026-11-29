"""Checks the runtime settings against a running emulator (firmware/emulator.yaml exposes the native API).

Usage: .venv/bin/python tests/emulator_settings.py set   <token>   # change settings, check write-only token
       .venv/bin/python tests/emulator_settings.py check <token>   # after a restart: values persisted
The token is passed as an argument only to check that it never comes back through the API.
"""
import asyncio
import sys

from aioesphomeapi import APIClient

TOKEN = "Nightscout token (read-only Subject)"


async def main(mode, token):
    cli = APIClient("127.0.0.1", 6053, None)
    await cli.connect(login=True)
    infos, _ = await cli.list_entities_services()
    assert not any("store" in i.object_id for i in infos), "internal token entity must not be exposed"
    key = {i.name: i.key for i in infos}
    states = {}
    cli.subscribe_states(lambda s: states.__setitem__(s.key, s.state))

    async def settle():
        await asyncio.sleep(3)
        return {oid: states.get(k) for oid, k in key.items()}

    s = await settle()
    assert token not in map(str, s.values()), "token leaked through the API"

    if mode == "set":
        cli.number_command(key["Low threshold"], 80)
        cli.number_command(key["High threshold"], 160)
        cli.number_command(key["Very low threshold"], 60)
        s = await settle()
        assert s["Low threshold"] == 80 and s["High threshold"] == 160, s
        cli.number_command(key["Low threshold"], 59)  # inside the entity range but below very low 60
        s = await settle()
        assert (s["Very low threshold"], s["Low threshold"], s["High threshold"]) == (60, 80, 160), s
        cli.text_command(key[TOKEN], token)
        s = await settle()
        assert s[TOKEN] == "set", s
        assert token not in map(str, s.values()), "token leaked through the API"
        # Changing an already set URL must clear the token (no exfiltration to another server).
        url = s["Nightscout URL"]
        cli.text_command(key["Nightscout URL"], "http://127.0.0.1:9")
        s = await settle()
        assert s[TOKEN] == "not set", s
        cli.text_command(key["Nightscout URL"], url)
        cli.text_command(key[TOKEN], token)
        s = await settle()
        assert s[TOKEN] == "set" and s["Nightscout URL"] == url, s
    s = await settle()
    assert "Units" not in s, "units follow the language (globe icon), not a web setting"
    assert (s["Very low threshold"], s["Low threshold"], s["High threshold"]) == (60, 80, 160), s
    assert s[TOKEN] == "set", s
    print("OK", mode, {k: v for k, v in s.items() if k != TOKEN})
    await cli.disconnect()


asyncio.run(main(sys.argv[1], sys.argv[2]))
