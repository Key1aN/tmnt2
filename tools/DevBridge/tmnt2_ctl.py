#!/usr/bin/env python3
"""Zero-dependency CLI client for the TMNT2 Live Dev Bridge (127.0.0.1:20042)."""

import argparse
import json
import os
import subprocess
import sys
import urllib.error
import urllib.parse
import urllib.request


def request(port: int, method: str, path: str, params=None) -> dict:
    url = f"http://127.0.0.1:{port}{path}"
    if params:
        url += "?" + urllib.parse.urlencode(params)
    req = urllib.request.Request(url, method=method)
    try:
        with urllib.request.urlopen(req, timeout=6.0) as resp:
            raw = resp.read().decode("utf-8", errors="replace")
            return json.loads(raw)
    except urllib.error.HTTPError as e:
        raw = e.read().decode("utf-8", errors="replace")
        try:
            data = json.loads(raw)
        except Exception:
            data = {"ok": False, "status": e.code, "error": raw}
        print(json.dumps(data, indent=2))
        sys.exit(1)
    except Exception as e:
        print(json.dumps({"ok": False, "error": f"bridge unreachable at {url}: {e}"}, indent=2))
        sys.exit(1)


def main() -> None:
    parser = argparse.ArgumentParser(description="Control a running TMNT2_Dev.exe instance live.")
    parser.add_argument("--port", type=int, default=20042, help="DevBridge port (default: 20042)")
    sub = parser.add_subparsers(dest="cmd", required=True)

    sub.add_parser("ping", help="Check bridge connectivity and status")
    sub.add_parser("state", help="Print live game, graphics, lighting, and DLL state")
    sub.add_parser("reload-graphics", help="Reload TMNT2_graphics.ini")
    sub.add_parser("reload-lighting", help="Reload TMNT2_lighting.ini")

    p_sh = sub.add_parser("reload-shaders", help="Hot-reload SM3 shader binaries into D3D9")
    p_sh.add_argument("--dir", default="", help="Directory containing *.hlsl.bin")
    p_sh.add_argument("--build", action="store_true", help="Run tools/EnhancedGraphics/build_shaders.py first")

    p_sg = sub.add_parser("set-graphics", help="Set an Enhanced Graphics key, enabled=0|1, or preset=0..3")
    p_sg.add_argument("key")
    p_sg.add_argument("value")

    p_sl = sub.add_parser("set-lighting", help="Set a Cool Lighting key/index or enabled=0|1")
    p_sl.add_argument("key")
    p_sl.add_argument("value")

    p_sd = sub.add_parser("set-difficulty", help="Set a Debug Difficulty setting index or preset")
    p_sd.add_argument("setting")
    p_sd.add_argument("value")

    p_w = sub.add_parser("warp", help="Warp cleanly to any stage (e.g. st42nb, m42nb, st60x_a01)")
    p_w.add_argument("stage")
    p_w.add_argument("--char", default="", help="Character (leo|rap|mic|don|sla|cas|kar|spl)")

    sub.add_parser("reload-stage", help="Reload current stage (picks up loose dev_override files)")

    p_cl = sub.add_parser("combatlab", help="Run a Combat Lab action")
    p_cl.add_argument("action", choices=["reset", "spawn", "clear", "god_on", "god_off",
                                         "ai_original", "ai_passive", "ai_aggressive"])

    p_shot = sub.add_parser("screenshot", help="Capture running game window to a 24-bit BMP file")
    p_shot.add_argument("out", help="Output .bmp path")

    sub.add_parser("override-list", help="List loose-file overrides loaded from disk")
    p_os = sub.add_parser("override-set", help="Change active loose-file override directory")
    p_os.add_argument("dir")

    p_dll = sub.add_parser("reload-dll", help="Shadow-copy and hot-reload a LiveMod DLL")
    p_dll.add_argument("path", nargs="?", default="")
    sub.add_parser("unload-dll", help="Unload the active LiveMod DLL")

    sub.add_parser("graphics-keys", help="List all Enhanced Graphics keys and live values")
    sub.add_parser("lighting-keys", help="List all Cool Lighting keys and live values")

    p_box = sub.add_parser("spawn-box", help="Spawn a breakable box/vase next to P1")
    p_box.add_argument("item", nargs="?", default="red")

    p_item = sub.add_parser("spawn-item", help="Spawn a loose item next to P1")
    p_item.add_argument("item", nargs="?", default="red")

    p_enemy = sub.add_parser("spawn-enemy", help="Spawn enemy(ies) in front of P1")
    p_enemy.add_argument("id")
    p_enemy.add_argument("count", nargs="?", default="1")

    p_ps = sub.add_parser("player-set", help="Adjust P1 HP, god mode, or position")
    p_ps.add_argument("--hp", default="")
    p_ps.add_argument("--god", default="")
    p_ps.add_argument("--x", default="")
    p_ps.add_argument("--y", default="")
    p_ps.add_argument("--z", default="")

    args = parser.parse_args()
    repo_root = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))

    if args.cmd == "ping":
        data = request(args.port, "GET", "/ping")
    elif args.cmd == "state":
        data = request(args.port, "GET", "/state")
    elif args.cmd == "reload-graphics":
        data = request(args.port, "POST", "/reload/graphics")
    elif args.cmd == "reload-lighting":
        data = request(args.port, "POST", "/reload/lighting")
    elif args.cmd == "reload-shaders":
        if args.build:
            script = os.path.join(repo_root, "tools", "EnhancedGraphics", "build_shaders.py")
            r = subprocess.run([sys.executable, script], cwd=repo_root)
            if r.returncode != 0:
                sys.exit(r.returncode)
        shader_dir = os.path.abspath(args.dir) if args.dir else os.path.join(repo_root, "build", "eg_shaders")
        data = request(args.port, "POST", "/reload/shaders", {"dir": shader_dir})
    elif args.cmd == "set-graphics":
        if args.key in ("enabled", "preset"):
            data = request(args.port, "POST", "/graphics/set", {args.key: args.value})
        else:
            data = request(args.port, "POST", "/graphics/set", {"key": args.key, "value": args.value})
    elif args.cmd == "set-lighting":
        if args.key == "enabled":
            data = request(args.port, "POST", "/lighting/set", {"enabled": args.value})
        else:
            data = request(args.port, "POST", "/lighting/set", {"key": args.key, "value": args.value})
    elif args.cmd == "set-difficulty":
        if args.setting == "preset":
            data = request(args.port, "POST", "/difficulty/set", {"preset": args.value})
        else:
            data = request(args.port, "POST", "/difficulty/set", {"setting": args.setting, "value": args.value})
    elif args.cmd == "warp":
        params = {"stage": args.stage}
        if args.char:
            params["char"] = args.char
        data = request(args.port, "POST", "/stage/warp", params)
    elif args.cmd == "reload-stage":
        data = request(args.port, "POST", "/stage/reload")
    elif args.cmd == "combatlab":
        data = request(args.port, "POST", "/combatlab/action", {"cmd": args.action})
    elif args.cmd == "screenshot":
        data = request(args.port, "POST", "/screenshot", {"out": os.path.abspath(args.out)})
    elif args.cmd == "override-list":
        data = request(args.port, "GET", "/override/list")
    elif args.cmd == "override-set":
        data = request(args.port, "POST", "/override/set", {"dir": os.path.abspath(args.dir)})
    elif args.cmd == "reload-dll":
        params = {"path": os.path.abspath(args.path)} if args.path else None
        data = request(args.port, "POST", "/dll/reload", params)
    elif args.cmd == "unload-dll":
        data = request(args.port, "POST", "/dll/unload")
    elif args.cmd == "graphics-keys":
        data = request(args.port, "GET", "/graphics/keys")
    elif args.cmd == "lighting-keys":
        data = request(args.port, "GET", "/lighting/keys")
    elif args.cmd == "spawn-box":
        data = request(args.port, "POST", "/spawn/box", {"item": args.item})
    elif args.cmd == "spawn-item":
        data = request(args.port, "POST", "/spawn/item", {"item": args.item})
    elif args.cmd == "spawn-enemy":
        data = request(args.port, "POST", "/spawn/enemy", {"id": args.id, "count": args.count})
    elif args.cmd == "player-set":
        params = {}
        if args.hp:
            params["hp"] = args.hp
        if args.god:
            params["god"] = args.god
        if args.x:
            params["x"] = args.x
        if args.y:
            params["y"] = args.y
        if args.z:
            params["z"] = args.z
        data = request(args.port, "POST", "/player/set", params)
    else:
        parser.error(f"Unknown command: {args.cmd}")
        return

    print(json.dumps(data, indent=2))


if __name__ == "__main__":
    main()
