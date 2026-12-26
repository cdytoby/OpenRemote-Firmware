"""PlatformIO extra script: run very long commands on Windows without cmd.exe.

SCons starts every command through cmd.exe, which accepts 8191 characters.
Generating the ESP-IDF linker script names about 100 files by their full path
and can exceed that, depending on where the repository is. Windows itself
accepts 32767, so longer commands are started directly.
"""
import subprocess
import sys

Import("env")

if sys.platform == "win32":
    through_cmd = env["SPAWN"]

    def spawn(sh, escape, cmd, args, spawn_env):
        command = " ".join(args)
        if len(command) < 8000:
            return through_cmd(sh, escape, cmd, args, spawn_env)
        return subprocess.call(command, env=spawn_env)

    env.Replace(SPAWN=spawn)
