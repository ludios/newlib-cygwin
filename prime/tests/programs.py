#!/usr/bin/env python3
"""Tests which run real programs, as a user would: shells, editors and tmux in
a terminal, ssh, web servers, gpg-agent, make, and so on.

They need a Cygwin with these programs; tests of missing ones are skipped.
They also run on Linux. Usage: programs.py [-v] [-f] [CLASS[.TEST]]..."""

import asyncio
import contextlib
import fcntl
import hashlib
import os
import pty
import re
import select
import shutil
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import termios
import textwrap
import time
import unittest
import urllib.request
from collections.abc import Callable
from pathlib import Path

CYGWIN = sys.platform == "cygwin"

# The machine can be busy, so nothing here is a tight limit.
PATIENCE = 60

# A Windows program, which asks for something in the terminal, and repeats it
ASK_IN_WINDOWS = "/cygdrive/c/Windows/System32/cmd.exe /v:on /c " \
                 "'set /p x=ready: & echo got !x!'"


def needs(*programs: str) -> Callable:
    """Skip a test, or all of a class, unless all these programs are there."""
    missing = [program for program in programs if not shutil.which(program)]
    return unittest.skipIf(missing, f"no {', '.join(missing)}")


def run(*command: str | Path, **options) -> str:
    """Run a command, which must succeed, and return its output."""
    done = subprocess.run(
        [str(part) for part in command],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
        timeout=PATIENCE, **{"stdin": subprocess.DEVNULL, **options},
    )
    output = done.stdout.decode(errors="replace")
    if done.returncode != 0:
        raise AssertionError(f"{command} returned {done.returncode}:\n{output}")
    return output


def wait_until(condition: Callable[[], object], what: str) -> None:
    end = time.monotonic() + PATIENCE
    while not condition():
        if time.monotonic() > end:
            raise AssertionError(f"gave up waiting for {what}")
        time.sleep(0.05)


def free_port() -> int:
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def is_listening(port: int) -> bool:
    with socket.socket() as s:
        return s.connect_ex(("127.0.0.1", port)) == 0


def make_big_file(path: Path, megabytes: int) -> str:
    """Write a file whose blocks all differ, and return its checksum."""
    checksum = hashlib.sha256()
    with path.open("wb") as file:
        for i in range(megabytes):
            block = hashlib.shake_128(str(i).encode()).digest(1 << 20)
            checksum.update(block)
            file.write(block)
    return checksum.hexdigest()


def checksum_of(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


class Terminal:
    """A terminal of 80x24 characters, in which a program runs."""

    def __init__(self, *command: str | Path, cwd: Path, **env: str) -> None:
        """Start a command. env: what to add to its environment"""
        self.output = ""
        self.unanswered = ""  # Output that might contain a question
        self.pid, self.master = pty.fork()
        if self.pid == 0:
            try:
                os.chdir(cwd)
                os.environ.update({"TERM": "xterm", "PS1": "prompt> ", **env})
                os.execvp(str(command[0]), [str(part) for part in command])
            finally:
                os._exit(127)
        size = struct.pack("HHHH", 24, 80, 0, 0)
        fcntl.ioctl(self.master, termios.TIOCSWINSZ, size)

    def __enter__(self) -> "Terminal":
        return self

    def __exit__(self, *unused: object) -> None:
        self.close()

    def read(self) -> bool:
        """Wait for more output for a while. Return False at its end."""
        ready, _, _ = select.select([self.master], [], [], 0.5)
        if not ready:
            return True
        try:
            data = os.read(self.master, 65536)
        except OSError:  # Linux reports the end like that.
            data = b""
        text = data.decode(errors="replace")
        # Tell where the cursor is. Windows asks for that when it starts a
        # program, and waits for the answer.
        self.unanswered += text
        while "\033[6n" in self.unanswered:
            self.unanswered = self.unanswered.partition("\033[6n")[2]
            self.send("\033[1;1R")
        self.unanswered = self.unanswered[-3:]  # The rest might come later.
        self.output += text
        return bool(data)

    def expect(self, pattern: str) -> str:
        """Wait until the output has what the regular expression describes,
        then forget it and what came before. Return what matched."""
        end = time.monotonic() + PATIENCE
        while not (match := re.search(pattern, self.output)):
            if not self.read() or time.monotonic() > end:
                raise AssertionError(
                    f"no {pattern!r} in ...{self.output[-1000:]!r}")
        self.output = self.output[match.end():]
        return match[0]

    def send(self, text: str) -> None:
        """Type something."""
        os.write(self.master, text.encode())

    def prompt(self) -> None:
        """Wait until a shell is ready for a command."""
        self.expect("prompt>")
        time.sleep(0.2)

    def finish(self) -> int:
        """Wait until the program ends, and return its exit status."""
        end = time.monotonic() + PATIENCE
        while self.read():
            if time.monotonic() > end:
                raise AssertionError(
                    f"the terminal is still open: ...{self.output[-1000:]!r}")
        return self.wait()

    def wait(self) -> int:
        result = []

        def has_ended() -> bool:
            pid, status = os.waitpid(self.pid, os.WNOHANG)
            result.append(status)
            return pid == self.pid

        wait_until(has_ended, "the program in the terminal to end")
        self.pid = 0
        return os.waitstatus_to_exitcode(result[-1])

    def close(self) -> None:
        """Close the window, whatever runs in it."""
        if self.master >= 0:
            os.close(self.master)
            self.master = -1
        if self.pid:
            with contextlib.suppress(ProcessLookupError):
                os.kill(self.pid, signal.SIGKILL)
            self.wait()


class ProgramTest(unittest.TestCase):
    """What all tests have: a new directory, and a way to start servers."""

    def setUp(self) -> None:
        # Not below $TMPDIR, because names of sockets have to be short.
        self.directory = Path(tempfile.mkdtemp(prefix="t-", dir="/tmp"))
        self.addCleanup(shutil.rmtree, self.directory, ignore_errors=True)

    def start(self, *command: str | Path, **options) -> subprocess.Popen:
        """Start a command, which gets ended after the test."""
        log = (self.directory / "log").open("ab")
        process = subprocess.Popen(
            [str(part) for part in command],
            **{"stdin": subprocess.DEVNULL, "stdout": log, "stderr": log,
               "cwd": self.directory, "start_new_session": True, **options},
        )
        log.close()

        def end() -> None:
            process.terminate()
            with contextlib.suppress(subprocess.TimeoutExpired):
                process.wait(5)
            with contextlib.suppress(ProcessLookupError, PermissionError):
                os.killpg(process.pid, signal.SIGKILL)
            process.wait(PATIENCE)
            for pipe in (process.stdin, process.stdout):
                if pipe:
                    pipe.close()

        self.addCleanup(end)
        return process

    def serve(self, port: int, *command: str | Path) -> subprocess.Popen:
        """Start a server, and wait until its port is open."""
        process = self.start(*command)

        def is_ready() -> bool:
            if process.poll() is not None:
                log = (self.directory / "log").read_text(errors="replace")
                self.fail(f"{command[0]} ended:\n{log}")
            return is_listening(port)

        wait_until(is_ready, f"{command[0]} to listen")
        return process

    def terminal(self, *command: str | Path, **env: str) -> Terminal:
        window = Terminal(*command, cwd=self.directory, **env)
        self.addCleanup(window.close)
        return window


class ShellTests:
    """The tests for each shell below"""

    COMMAND: tuple[str, ...]

    def shell(self) -> Terminal:
        """Start the shell in a terminal."""
        shell = self.terminal(*self.COMMAND, TERM="dumb")
        shell.prompt()
        return shell

    def test_interrupt(self) -> None:
        """Ctrl+C ends a program, or gives a new prompt."""
        shell = self.shell()
        for _ in range(3):
            shell.send("sleep 1000\r")
            shell.expect("\n")
            time.sleep(0.3)
            shell.send("\x03")
            shell.prompt()
            shell.send("abc")
            time.sleep(0.2)
            shell.send("\x03")
            shell.prompt()
        shell.send("echo $((6 * 7))\r")
        shell.expect(r"\n42\r")
        shell.send("exit 5\r")
        self.assertEqual(shell.finish(), 5)

    def test_job_control(self) -> None:
        """Ctrl+Z stops a program, and fg continues it."""
        shell = self.shell()
        shell.send("cat\r")
        shell.expect("\n")
        shell.send("one\r")
        shell.expect("one\r\none\r\n")
        shell.send("\x1a")
        shell.prompt()
        shell.send("fg\r")
        shell.expect("cat\r+\n")
        shell.send("two\r")
        shell.expect("two\r\ntwo\r\n")
        shell.send("\x04")
        shell.prompt()

    def test_close_during_output(self) -> None:
        """The terminal can be closed while a program writes, or after
        Ctrl+S."""
        for keys in ("", "\x13"):
            shell = self.shell()
            shell.send("while :; do echo $((6 * 7)); done\r")
            shell.expect(r"\n42\r")
            shell.send(keys)
            time.sleep(0.3)
            shell.close()

    @unittest.skipUnless(CYGWIN, "needs Windows programs")
    def test_windows_program(self) -> None:
        """Windows programs get their input, also after Ctrl+C."""
        shell = self.shell()
        for word in ("first", "second", "third"):
            shell.send("abc")
            time.sleep(0.2)
            shell.send("\x03")
            shell.prompt()
            shell.send(f"{ASK_IN_WINDOWS}\r")
            shell.expect("(?s)ready.*ready: ")
            shell.send(f"{word}\r")
            shell.expect(f"got {word}")
            shell.prompt()

    def test_much_output(self) -> None:
        """All of much output arrives, in the right order."""
        shell = self.shell()
        shell.send("seq 200000 | cat; echo en''d\r")
        shell.expect(r"\n")
        end = time.monotonic() + PATIENCE
        while "end\r\n" not in shell.output:
            self.assertLess(time.monotonic(), end)
            shell.read()
        numbers = re.findall(r"\d+", shell.output.split("end\r\n")[0])
        self.assertEqual(numbers, [str(i + 1) for i in range(200000)])

    def test_pipes(self) -> None:
        """Pipelines, background jobs and command substitution work."""
        script = """
            for i in $(seq 40); do echo $i | cat | sed s/^/x/ & done | wc -l
            wait
            yes | head -n 100000 | sort -u
            x=$(for i in 1 2 3; do (echo $i); done); echo $x
            { echo a; echo b >&2; } 2>&1 | sort | tr -d '\\n'
        """
        words = run(self.COMMAND[0], "-c", script).split()
        self.assertEqual(words, ["40", "y", "1", "2", "3", "ab"])


@needs("bash")
class Bash(ShellTests, ProgramTest):
    COMMAND = ("bash", "--norc", "--noprofile", "-i")

    def test_sockets(self) -> None:
        """bash can use a TCP socket, which it moves to another descriptor."""
        port = free_port()
        self.serve(port, sys.executable, "-c", ECHO_SERVER, str(port))
        output = run("bash", "-c", f"""
            for i in 1 2 3 4 5; do
                exec 3<>/dev/tcp/127.0.0.1/{port}
                echo hello $i >&3; read reply <&3; echo $reply; exec 3>&-
            done""")
        self.assertEqual(output, "".join(f"hello {i + 1}\n"
                                         for i in range(5)))


@needs("dash")
class Dash(ShellTests, ProgramTest):
    COMMAND = ("dash", "-i")

    @unittest.skipUnless(CYGWIN, "on Linux, dash needs another key first")
    def test_interrupt(self) -> None:
        super().test_interrupt()


@needs("zsh")
class Zsh(ShellTests, ProgramTest):
    COMMAND = ("zsh", "-f", "-i")


class ScreenPrograms(ProgramTest):
    def type_and_save(self, editor: Terminal, *keys: str) -> None:
        for some in keys:
            editor.send(some)
            time.sleep(0.3)
        self.assertEqual(editor.finish(), 0)
        text = (self.directory / "file").read_text()
        self.assertEqual(text, "first line\nsecond line\n")

    @needs("vim")
    def test_vim(self) -> None:
        editor = self.terminal("vim", "-u", "NONE", "-N", "file")
        editor.expect("file")
        self.type_and_save(editor, "ifirst line\rsecond", " line", "\x1b",
                           ":wq\r")

    @needs("nano")
    def test_nano(self) -> None:
        editor = self.terminal("nano", "--ignorercfiles", "file")
        editor.expect("file")
        self.type_and_save(editor, "first line\rsecond line", "\x18", "y",
                           "\r")

    @needs("less")
    def test_less(self) -> None:
        lines = "".join(f"line {i}\n" for i in range(100000))
        (self.directory / "file").write_text(lines)
        pager = self.terminal("less", "-X", "file")
        for keys, shown in (("", "line 22"), ("G", "line 99999"),
                            ("g/line 777$\r", "line 790"), ("q", "")):
            pager.send(keys)
            pager.expect(shown)
        self.assertEqual(pager.finish(), 0)

    @needs("less")
    def test_less_interrupted(self) -> None:
        """Ctrl+C stops waiting for a pipe that sends nothing."""
        pager = self.terminal("sh", "-c", "(echo start; sleep 1000) | less -X")
        pager.expect("start")
        pager.send("G")
        time.sleep(0.5)
        pager.send("\x03")
        time.sleep(0.5)
        pager.send("q")
        self.assertEqual(pager.finish(), 0)

    @needs("tig", "git")
    def test_tig(self) -> None:
        make_repository(self.directory / "repository", commits=3)
        viewer = self.terminal("tig", "-C", "repository", HOME=str(
            self.directory))
        viewer.expect("Commit 2")
        viewer.send("j\r")
        viewer.expect("Commit 1")
        viewer.send("Q")
        self.assertEqual(viewer.finish(), 0)

    @needs("script")
    def test_script(self) -> None:
        """script(1) passes on input and output, and the exit status."""
        window = self.terminal("script", "-q", "-e", "-c",
                               "read x; echo got $x; exit 3", "typescript")
        time.sleep(0.5)
        window.send("hello\r")
        window.expect("got hello")
        self.assertEqual(window.finish(), 3)
        text = (self.directory / "typescript").read_text()
        self.assertIn("got hello", text)

    @needs("expect")
    def test_expect(self) -> None:
        script = """
            set timeout 50
            spawn sh
            for {set i 0} {$i < 20} {incr i} {
                send "echo a$i''b\\r"
                expect timeout {exit 1} "a${i}b"
            }
            send "exit 7\\r"
            expect timeout {exit 1} eof
            exit [lindex [wait] 3]
        """
        done = subprocess.run(["expect", "-c", script], timeout=PATIENCE,
                              capture_output=True)
        self.assertEqual(done.returncode, 7, done.stdout)


@needs("tmux")
class Tmux(ProgramTest):
    SHELL = "PS1='prompt> ' TERM=dumb exec sh"

    def setUp(self) -> None:
        super().setUp()
        self.name = str(self.directory / "socket")
        self.tmux("-f", "/dev/null", "new-session", "-d", "-x", "80", "-y",
                  "24", self.SHELL)
        self.addCleanup(subprocess.run, ["tmux", "-S", self.name,
                                         "kill-server"], capture_output=True)

    def tmux(self, *arguments: str) -> str:
        return run("tmux", "-S", self.name, *arguments, cwd=self.directory,
                   env={**os.environ, "TERM": "xterm", "SHELL": "/bin/sh"})

    def wait_for(self, text: str, pane: str = "") -> None:
        wait_until(lambda: text in self.tmux("capture-pane", "-p", "-t", pane),
                   f"{text!r} in tmux")

    def test_panes(self) -> None:
        """Several programs run at once, and each gets its own keys."""
        for _ in range(3):
            self.tmux("split-window", self.SHELL)
            self.tmux("select-layout", "tiled")
        for i in range(4):
            self.tmux("send-keys", "-t", f":.{i}", f"echo $((6 * 7)){i}x",
                      "Enter")
        for i in range(4):
            self.wait_for(f"42{i}x", f":.{i}")
        self.tmux("kill-pane", "-t", ":.1")
        self.assertEqual(len(self.tmux("list-panes").splitlines()), 3)

    def test_clients(self) -> None:
        """Two terminals show the same session."""
        clients = [self.terminal("tmux", "-S", self.name, "attach")
                   for _ in range(2)]
        for client in clients:
            client.prompt()
        clients[0].send("echo $((6 * 7))x\r")
        for client in clients:
            client.expect("42x")  # "42" alone also sets a color.
        # tmux takes keys that come at once for a paste.
        clients[0].send("\x02")
        time.sleep(0.2)
        clients[0].send("d")
        clients[0].expect("detached")
        self.assertEqual(clients[0].finish(), 0)
        clients[1].send("exit\r")
        clients[1].expect("exited")
        self.assertEqual(clients[1].finish(), 0)

    def test_close_during_output(self) -> None:
        """The server goes on after a pane or a client ends during a flood."""
        client = self.terminal("tmux", "-S", self.name, "attach")
        client.prompt()
        self.tmux("split-window", "yes")
        time.sleep(0.5)
        self.tmux("kill-pane", "-t", ":.1")
        self.tmux("split-window", "yes")
        time.sleep(0.5)
        client.close()
        self.tmux("kill-pane", "-t", ":.1")
        self.tmux("send-keys", "echo $((6 * 7))x", "Enter")
        self.wait_for("42x")

    @unittest.skipUnless(CYGWIN, "needs Windows programs")
    def test_windows_program(self) -> None:
        """Windows programs in two panes get their own keys."""
        self.tmux("split-window", self.SHELL)
        for pane in (":.0", ":.1"):
            self.tmux("send-keys", "-t", pane, ASK_IN_WINDOWS, "Enter")
        for pane in (":.0", ":.1"):
            wait_until(lambda: re.search(r"(?m)^ready:", self.tmux(
                "capture-pane", "-p", "-t", pane)), "cmd.exe to ask")
            self.tmux("send-keys", "-t", pane, f"word{pane[2]}", "Enter")
        for pane in (":.0", ":.1"):
            self.wait_for(f"got word{pane[2]}", pane)


@needs("screen")
class Screen(ProgramTest):
    def test_detach(self) -> None:
        """A session goes on after its terminal has been closed."""
        directory = self.directory / "screens"
        directory.mkdir(mode=0o700)
        env = {"SCREENDIR": str(directory), "HOME": str(self.directory),
               "SHELL": "/bin/sh"}
        (self.directory / ".screenrc").write_text("startup_message off\n")
        with self.terminal("screen", "-S", "x", **env) as window:
            window.prompt()
            window.send("x=$((6 * 7)); echo a$x\r")
            window.expect("a42")
        with self.terminal("screen", "-d", "-r", "x", **env) as window:
            window.prompt()
            window.send("echo b$x\r")
            window.expect("b42")
            window.send("exit\r")
            window.expect("terminating")
            self.assertEqual(window.finish(), 0)


@needs("ssh", "ssh-keygen", "sshd")
class Ssh(ProgramTest):
    def setUp(self) -> None:
        super().setUp()
        d = self.directory
        self.port = free_port()
        for key in ("host", "user"):
            run("ssh-keygen", "-q", "-t", "ed25519", "-N", "", "-f", d / key)
        shutil.copy(d / "user.pub", d / "authorized")
        (d / "sshd_config").write_text(textwrap.dedent(f"""\
            Port {self.port}
            ListenAddress 127.0.0.1
            HostKey {d}/host
            PidFile {d}/pid
            AuthorizedKeysFile {d}/authorized
            StrictModes no
            KbdInteractiveAuthentication no
            PasswordAuthentication no
            MaxStartups 100
            Subsystem sftp internal-sftp
        """))
        self.serve(self.port, shutil.which("sshd"), "-D", "-e", "-f",
                   d / "sshd_config")
        (d / "ssh_config").write_text(textwrap.dedent(f"""\
            Host server
                HostName 127.0.0.1
                Port {self.port}
                IdentityFile {d}/user
                UserKnownHostsFile {d}/known
                StrictHostKeyChecking no
                LogLevel ERROR
        """))
        self.ssh = ["ssh", "-F", str(d / "ssh_config")]

    def test_commands(self) -> None:
        """Output, errors and the exit status arrive, many times."""
        for i in range(10):
            done = subprocess.run(
                [*self.ssh, "server", f"cat; echo {i} >&2; exit {i}"],
                input=b"hello", capture_output=True, timeout=PATIENCE)
            self.assertEqual((done.stdout, done.stderr, done.returncode),
                             (b"hello", f"{i}\n".encode(), i))

    def test_big_data(self) -> None:
        """Nothing gets lost in either direction."""
        checksum = make_big_file(self.directory / "big", 50)
        with (self.directory / "big").open("rb") as big, \
                (self.directory / "copy").open("wb") as copy:
            done = subprocess.run([*self.ssh, "server", "cat"], stdin=big,
                                  stdout=copy, timeout=PATIENCE)
        self.assertEqual(done.returncode, 0)
        self.assertEqual(checksum_of(self.directory / "copy"), checksum)

    @needs("scp", "sftp")
    def test_copy_files(self) -> None:
        checksum = make_big_file(self.directory / "big", 20)
        config = ("-F", str(self.directory / "ssh_config"))
        run("scp", "-q", *config, self.directory / "big",
            f"server:{self.directory}/copy")
        self.assertEqual(checksum_of(self.directory / "copy"), checksum)
        batch = f"get {self.directory}/copy {self.directory}/copy2\nls -l\n"
        with tempfile.TemporaryFile() as commands:
            commands.write(batch.encode())
            commands.seek(0)
            run("sftp", "-q", "-b", "-", *config, "server", stdin=commands)
        self.assertEqual(checksum_of(self.directory / "copy2"), checksum)

    def test_terminal(self) -> None:
        """A shell in a terminal on the server works like one here."""
        shell = self.terminal(*self.ssh, "-tt", "server",
                              "PS1='prompt> ' exec sh")
        shell.prompt()
        for _ in range(3):
            shell.send("sleep 1000\r")
            shell.expect("\n")
            time.sleep(0.5)
            shell.send("\x03")
            shell.prompt()
        shell.send("stty size\r")
        shell.expect("24 80")
        shell.send("exit 4\r")
        self.assertEqual(shell.finish(), 4)

    def test_terminal_during_output(self) -> None:
        """ssh ends if its terminal is closed during much output, and so does
        the program on the server."""
        name = self.directory / "running"
        shell = self.terminal(*self.ssh, "-tt", "server",
                              f"echo $$ > {name}; exec yes")
        shell.expect("y\r\ny")
        shell.close()
        pid = int(name.read_text())

        def has_ended() -> bool:
            try:
                os.kill(pid, 0)
            except ProcessLookupError:
                return True
            return False

        wait_until(has_ended, "the program on the server to end")

    def test_forwarding(self) -> None:
        """Many connections go through ssh at once."""
        web, forwarded = free_port(), free_port()
        self.serve(web, sys.executable, "-c", ECHO_SERVER, str(web))
        self.serve(forwarded, *self.ssh, "-N", "-L",
                   f"{forwarded}:127.0.0.1:{web}", "server")
        self.assertEqual(asyncio.run(echo_many(20, "127.0.0.1", forwarded)),
                         20)

    @needs("ssh-agent", "ssh-add")
    def test_agent(self) -> None:
        """ssh gets the key from ssh-agent, over a Unix domain socket."""
        name = self.directory / "agent"
        self.start("ssh-agent", "-D", "-a", name)
        wait_until(name.exists, "ssh-agent to listen")
        env = {**os.environ, "SSH_AUTH_SOCK": str(name)}
        run("ssh-add", self.directory / "user", env=env)
        (self.directory / "user").unlink()
        self.assertIn("ED25519", run("ssh-add", "-l", env=env))
        for _ in range(5):
            self.assertEqual(run(*self.ssh, "server", "echo hello", env=env),
                             "hello\n")
        # Forwarded to the server, which asks for the list of keys
        self.assertIn("ED25519", run(*self.ssh, "-A", "server", "ssh-add -l",
                                     env=env))

    @needs("rsync")
    def test_rsync(self) -> None:
        source, target = self.directory / "source", self.directory / "target"
        source.mkdir()
        make_big_file(source / "big", 20)
        for i in range(300):
            (source / f"file{i}").write_text(str(i) * i)
        for _ in range(2):
            run("rsync", "-az", "-e", " ".join(self.ssh), f"{source}/",
                f"server:{target}/")
            run("diff", "-r", source, target)
            (source / "file7").write_text("something else")
            (target / "file8").unlink()

    @needs("git")
    def test_git(self) -> None:
        make_repository(self.directory / "original", commits=30)
        env = {**os.environ, "GIT_SSH_COMMAND": " ".join(self.ssh)}
        run("git", "clone", "-q", f"ssh://server{self.directory}/original",
            self.directory / "clone", env=env)
        run("git", "-C", self.directory / "clone", "fsck", "--strict")
        self.assertEqual(run("git", "-C", self.directory / "clone", "rev-list",
                             "--count", "HEAD"), "30\n")

    @needs("autossh")
    def test_autossh(self) -> None:
        """autossh kills ssh and starts it again when it's told to."""
        forwarded = free_port()
        autossh = self.serve(
            forwarded, "autossh", "-M", "0", *self.ssh[1:], "-N", "-L",
            f"{forwarded}:127.0.0.1:{self.port}", "server")
        for _ in range(2):
            wait_until(lambda: is_listening(forwarded), "ssh to listen")
            with socket.create_connection(("127.0.0.1", forwarded)) as s:
                self.assertEqual(s.recv(4), b"SSH-")
                autossh.send_signal(signal.SIGUSR1)
                with contextlib.suppress(ConnectionResetError):
                    while s.recv(1000):
                        pass


def make_repository(path: Path, commits: int) -> None:
    """Make a git repository with some history."""
    stream = "".join(
        f"commit refs/heads/main\ncommitter A <a@b> {1700000000 + i} +0000\n"
        f"data {len(f'Commit {i}')}\nCommit {i}\n"
        f"M 644 inline file{i % 7}\ndata {len(str(i) * 5000)}\n"
        f"{str(i) * 5000}\n" for i in range(commits))
    run("git", "init", "-q", "-b", "main", path)
    subprocess.run(["git", "-C", str(path), "fast-import", "--quiet"],
                   input=stream.encode(), check=True, timeout=PATIENCE)
    run("git", "-C", path, "reset", "-q", "--hard")


ECHO_SERVER = """
import socketserver, sys
class Echo(socketserver.BaseRequestHandler):
    def handle(self):
        while data := self.request.recv(65536):
            self.request.sendall(data)
class Server(socketserver.ThreadingTCPServer):
    request_queue_size = 100
Server(("127.0.0.1", int(sys.argv[1])), Echo).serve_forever()
"""


async def echo_many(count: int, host: str, port: int) -> int:
    """Send data over many connections at once to a server that returns it.
    Return for how many of them all of it came back."""

    async def echo(i: int) -> bool:
        data = bytes([i]) * 300000
        reader, writer = await asyncio.open_connection(host, port)
        writer.write(data)
        received = await reader.readexactly(len(data))
        writer.close()
        return received == data

    async with asyncio.timeout(PATIENCE):
        return sum(await asyncio.gather(*map(echo, range(count))))


@needs("gpg", "gpg-agent")
class Gpg(ProgramTest):
    """gpg talks to its agent over Unix domain sockets."""

    def setUp(self) -> None:
        super().setUp()
        self.home = self.directory / "h"
        self.home.mkdir(mode=0o700)
        self.addCleanup(subprocess.run, ["gpgconf", "--homedir", str(
            self.home), "--kill", "all"], capture_output=True)

    def gpg(self, *arguments: str | Path, **options) -> str:
        return run("gpg", "--homedir", self.home, "--batch", "--yes",
                   "--pinentry-mode", "loopback", "--passphrase", "secret",
                   "--trust-model", "always", *arguments, **options)

    def test_sign_and_encrypt(self) -> None:
        self.gpg("--quick-generate-key", "tester", "ed25519", "sign", "never")
        fingerprint = re.search(r"fpr:+(\w+):", self.gpg(
            "--with-colons", "--list-keys"))[1]
        self.gpg("--quick-add-key", fingerprint, "cv25519", "encr", "never")
        text = self.directory / "text"
        make_big_file(text, 5)
        for _ in range(3):
            self.gpg("--detach-sign", text)
            self.assertIn("Good signature", self.gpg("--verify", f"{text}.sig",
                                                     text))
        self.gpg("--encrypt", "-r", "tester", text)
        self.gpg("-o", self.directory / "again", "--decrypt", f"{text}.gpg")
        self.assertEqual(checksum_of(text),
                         checksum_of(self.directory / "again"))

    def test_many_clients(self) -> None:
        """The agent serves many clients at the same time."""
        self.gpg("--quick-generate-key", "tester", "ed25519", "sign", "never")
        processes = [self.start(
            "gpg-connect-agent", "--homedir", self.home, "getinfo pid",
            "keyinfo --list", "/bye", stdout=subprocess.PIPE)
            for _ in range(20)]
        replies = {p.communicate(timeout=PATIENCE)[0] for p in processes}
        self.assertEqual(len(replies), 1, "all have the same agent")
        self.assertIn(b"OK", replies.pop())

    @needs("pinentry-curses")
    def test_pinentry(self) -> None:
        """gpg-agent asks for the passphrase in the user's terminal."""
        self.gpg("--quick-generate-key", "tester", "ed25519", "sign", "never")
        (self.home / "gpg-agent.conf").write_text(
            f"pinentry-program {shutil.which('pinentry-curses')}\n")
        run("gpgconf", "--homedir", self.home, "--kill", "all")
        (self.directory / "text").write_text("text")
        window = self.terminal(
            "sh", "-c", "GPG_TTY=$(tty) gpg --homedir h --detach-sign text")
        window.expect("(?i)passphrase")
        time.sleep(1)
        window.send("secret\r")
        self.assertEqual(window.finish(), 0)
        self.assertIn("Good signature", self.gpg(
            "--verify", self.directory / "text.sig", self.directory / "text"))


@needs("httpd")
class Httpd(ProgramTest):
    def setUp(self) -> None:
        super().setUp()
        d = self.directory
        self.port = free_port()
        self.url = f"http://127.0.0.1:{self.port}"
        (d / "www").mkdir()
        self.checksum = make_big_file(d / "www/big", 30)
        (d / "www/small").write_text("small\n")
        root = Path("/usr/lib/httpd/modules" if CYGWIN else os.environ.get(
            "HTTPD_MODULES", "/usr/lib/httpd/modules"))
        modules = [("mpm_prefork", "mpm_prefork"), ("unixd", "unixd"),
                   ("authz_core", "authz_core")]
        load = "".join(f"LoadModule {name}_module {root}/mod_{file}.so\n"
                       for name, file in modules
                       if (root / f"mod_{file}.so").exists())
        (d / "httpd.conf").write_text(load + textwrap.dedent(f"""\
            ServerRoot {d}
            ServerName localhost
            PidFile {d}/pid
            DefaultRuntimeDir {d}
            ErrorLog {d}/errors
            Listen 127.0.0.1:{self.port}
            DocumentRoot {d}/www
            StartServers 5
            MaxRequestsPerChild 50
        """))
        self.server = self.serve(self.port, shutil.which("httpd"), "-DFOREGROUND",
                                 "-f", d / "httpd.conf")

    @needs("ab")
    def test_many_requests(self) -> None:
        output = run("ab", "-q", "-n", "1000", "-c", "10", "-k",
                     f"{self.url}/small")
        self.assertRegex(output, r"Complete requests: +1000\s")
        self.assertRegex(output, r"Failed requests: +0\s")

    def test_downloads(self) -> None:
        """Each program gets the whole file."""
        copy = self.directory / "copy"
        commands = {
            "curl": ("-s", "-o", copy),
            "wget": ("-q", "-O", copy),
            "aria2c": ("-q", "-x8", "-s8", "-k1M", "-d", copy.parent, "-o",
                       copy.name),
            "axel": ("-q", "-n", "5", "-o", copy),
        }
        for program, options in commands.items():
            if shutil.which(program):
                with self.subTest(program=program):
                    copy.unlink(missing_ok=True)
                    run(program, *options, f"{self.url}/big")
                    self.assertEqual(checksum_of(copy), self.checksum)

    def test_restart(self) -> None:
        """The server restarts and stops when it's told to."""
        for _ in range(2):
            self.server.send_signal(signal.SIGHUP)
            time.sleep(1)
            wait_until(lambda: is_listening(self.port), "the server")
            with urllib.request.urlopen(f"{self.url}/small") as reply:
                self.assertEqual(reply.read(), b"small\n")
        self.server.send_signal(signal.SIGTERM)
        self.server.wait(PATIENCE)
        self.assertFalse(is_listening(self.port))


class Tools(ProgramTest):
    @needs("nc")
    def test_netcat(self) -> None:
        """nc sends a file, and ends at the end of the file."""
        checksum = make_big_file(self.directory / "big", 20)
        for options in ((), ("-U",)):
            with self.subTest(options=options):
                port = free_port()
                address = ("server",) if options else ("127.0.0.1", str(port))
                copy = self.directory / "copy"
                with copy.open("wb") as output:
                    server = self.start("nc", "-l", *options, *address,
                                        stdout=output)
                time.sleep(1)
                with (self.directory / "big").open("rb") as big:
                    run("nc", "-N", *options, *address, stdin=big,
                        cwd=self.directory)
                self.assertEqual(server.wait(PATIENCE), 0)
                self.assertEqual(checksum_of(copy), checksum)

    @needs("make")
    def test_make(self) -> None:
        """make -j runs many jobs, also in a make below it."""
        (self.directory / "Makefile").write_text(textwrap.dedent("""\
            JOBS := $(shell seq 150)
            all: $(JOBS:%=job%) below
            job%: ; @echo $@ > $@; sleep 0.0$*
            below: ; @$(MAKE) $(JOBS:%=other%)
            other%: ; @echo $@ > $@
        """))
        output = run("make", "-j8", "-C", self.directory)
        self.assertNotIn("jobserver", output)
        self.assertEqual(len([*self.directory.glob("job*")]), 150)
        self.assertEqual(len([*self.directory.glob("other*")]), 150)

    @needs("pv")
    def test_pv(self) -> None:
        checksum = make_big_file(self.directory / "big", 50)
        output = run("sh", "-c", "pv -q big | cat | pv -q | sha256sum",
                     cwd=self.directory)
        self.assertEqual(output.split()[0], checksum)

    def test_compress(self) -> None:
        """Programs with several threads pass data through pipes."""
        checksum = make_big_file(self.directory / "big", 20)
        for program in ("xz -1 -T4", "zstd -q -T4", "gzip -1", "bzip2 -1"):
            if shutil.which(program.split()[0]):
                with self.subTest(program=program):
                    output = run("sh", "-c", f"cat big | {program} | {program}"
                                 " -d | sha256sum", cwd=self.directory)
                    self.assertEqual(output.split()[0], checksum)

    @needs("flock")
    def test_flock(self) -> None:
        """flock(1) lets only one process at a time go on."""
        script = "for i in 1 2 3 4 5; do flock lock sh -c '" \
                 "mkdir busy && sleep 0.01 && rmdir busy' || exit 1; done"
        processes = [self.start("sh", "-c", script) for _ in range(6)]
        self.assertEqual([p.wait(PATIENCE) for p in processes], [0] * 6)

    @needs("git")
    def test_git(self) -> None:
        """git's own server, pipes and threads"""
        port, repository = free_port(), self.directory / "original"
        make_repository(repository, commits=100)
        run("git", "-C", repository, "gc", "-q", "--aggressive")
        self.serve(port, "git", "daemon", "--export-all", "--listen=127.0.0.1",
                   f"--port={port}", "--reuseaddr",
                   f"--base-path={self.directory}")
        run("git", "clone", "-q", f"git://127.0.0.1:{port}/original",
            self.directory / "clone")
        run("git", "-C", self.directory / "clone", "fsck", "--strict")
        log = run("git", "-C", self.directory / "clone", "log", "-p", "--stat")
        self.assertEqual(log.count("\ncommit "), 99)

    @needs("rsync")
    def test_rsync_daemon(self) -> None:
        port, d = free_port(), self.directory
        (d / "files").mkdir()
        checksum = make_big_file(d / "files/big", 20)
        (d / "rsyncd.conf").write_text(
            f"port = {port}\naddress = 127.0.0.1\nuse chroot = no\n"
            f"[files]\npath = {d}/files\nread only = yes\n")
        self.serve(port, "rsync", "--daemon", "--no-detach", "--config",
                   d / "rsyncd.conf")
        run("rsync", "-a", f"rsync://127.0.0.1:{port}/files/", d / "copy")
        self.assertEqual(checksum_of(d / "copy/big"), checksum)


class Languages(ProgramTest):
    @needs("perl")
    def test_perl(self) -> None:
        """Processes, pipes, select() and Unix domain sockets in Perl"""
        output = run("perl", "-e", r"""
            use strict; use warnings; use IO::Select; use IPC::Open3;
            use IO::Socket::UNIX; use Socket;
            my $pid = open3(my $in, my $out, undef, "sort");
            print $in "$_\n" for reverse 100..199; close $in;
            my @lines = <$out>; waitpid($pid, 0);
            print scalar(@lines), $lines[0];
            my $server = IO::Socket::UNIX->new(Local => "s", Listen => 20)
                or die $!;
            for my $i (1..10) {
                next if fork;
                my $c = IO::Socket::UNIX->new(Peer => "s") or die $!;
                print $c "client $i\n"; shutdown($c, 1);
                exit(scalar(<$c>) eq "hello $i\n" ? 0 : 1);
            }
            my $all = IO::Select->new($server); my $served = 0;
            while ($served < 10) {
                for my $ready ($all->can_read(30)) {
                    if ($ready == $server) { $all->add($server->accept) }
                    else {
                        my ($i) = <$ready> =~ /(\d+)/;
                        print $ready "hello $i\n";
                        $all->remove($ready); close $ready; $served++;
                    }
                }
            }
            my $failed = 0;
            while (wait != -1) { $failed++ if $? }
            print "$served $failed\n";
        """, cwd=self.directory)
        self.assertEqual(output, "100100\n10 0\n")

    @needs("ruby")
    def test_ruby(self) -> None:
        """Threads, sockets, ptys and processes in Ruby"""
        output = run("ruby", "--disable-gems", "-e", r"""
            require "socket"; require "pty"; require "open3"
            server = UNIXServer.new("s")
            Thread.new { loop { Thread.new(server.accept) { |c|
                c.write(c.read); c.close } } }
            ok = 8.times.map { |i| Thread.new {
                UNIXSocket.open("s") { |c| data = i.to_s * 200000
                    writer = Thread.new { c.write(data); c.close_write }
                    same = c.read == data; writer.join; same } }
            }.map(&:value)
            puts ok.all?
            out, status = Open3.capture2e("sort", stdin_data: "b\na\n" * 9999)
            puts out.lines.size, status.exitstatus
            PTY.spawn("sh") { |r, w, pid|
                w.puts "echo $((6 * 7))x"; buffer = +""
                buffer << r.readpartial(100) until buffer.include?("42x")
                puts "pty"; w.puts "exit" }
        """, cwd=self.directory)
        self.assertEqual(output.split(), ["true", "19998", "0", "pty"])

    PYTHON = r"""
import multiprocessing, os, select, socket, subprocess, sys, threading
from concurrent.futures import ThreadPoolExecutor

def square(x): return x * x

if __name__ == "__main__":
    with multiprocessing.Pool(4) as pool:
        assert pool.map(square, range(1000)) == [x * x for x in range(1000)]
    big = b"0123456789abcdef" * 200000
    def filter_through_cat(i):
        p = subprocess.Popen(["cat"], stdin=subprocess.PIPE,
                             stdout=subprocess.PIPE)
        return p.communicate(big)[0] == big
    with ThreadPoolExecutor(8) as pool:
        assert all(pool.map(filter_through_cat, range(24)))
    a, b = socket.socketpair()
    received = []
    def receive():
        while True:
            data = b.recv(65536)
            if not data: break
            received.append(data)
    t = threading.Thread(target=receive); t.start()
    for i in range(200): a.sendall(b"%06d" % i * 1000)
    a.close(); t.join()
    assert b"".join(received) == b"".join(b"%06d" % i * 1000
                                          for i in range(200))
    print("fine")
"""

    def test_python(self) -> None:
        """Processes, pipes, threads and sockets in all versions of Python"""
        (self.directory / "script.py").write_text(self.PYTHON)
        for version in ("3", "3.8", "3.9", "3.12"):
            if shutil.which(f"python{version}"):
                with self.subTest(version=version):
                    self.assertEqual(run(f"python{version}",
                                         self.directory / "script.py"),
                                     "fine\n")

    @needs("python2.7")
    def test_python2(self) -> None:
        output = run("python2.7", "-c", textwrap.dedent("""\
            import select, socket, subprocess, SocketServer, threading
            class Echo(SocketServer.BaseRequestHandler):
                def handle(self):
                    self.request.sendall(self.request.recv(1000))
            class Server(SocketServer.ThreadingMixIn,
                         SocketServer.UnixStreamServer): pass
            server = Server("s", Echo)
            thread = threading.Thread(target=server.serve_forever)
            thread.daemon = True
            thread.start()
            for i in range(50):
                s = socket.socket(socket.AF_UNIX)
                s.connect("s"); s.sendall(b"hello")
                poll = select.poll(); poll.register(s, select.POLLIN)
                assert poll.poll(30000)
                assert s.recv(100) == b"hello"
                s.close()
            data = "x" * 1000000
            p = subprocess.Popen(["cat"], stdin=-1, stdout=-1)
            assert p.communicate(data)[0] == data
            print("fine")
        """), cwd=self.directory)
        self.assertEqual(output, "fine\n")

    def test_asyncio(self) -> None:
        """asyncio serves many clients over TCP."""

        async def serve(reader: asyncio.StreamReader,
                        writer: asyncio.StreamWriter) -> None:
            while data := await reader.read(65536):
                writer.write(data)
                await writer.drain()
            writer.close()

        async def main() -> int:
            server = await asyncio.start_server(serve, "127.0.0.1", 0,
                                                backlog=100)
            port = server.sockets[0].getsockname()[1]
            async with server:
                return await echo_many(50, "127.0.0.1", port)

        self.assertEqual(asyncio.run(main()), 50)


if __name__ == "__main__":
    unittest.main()
