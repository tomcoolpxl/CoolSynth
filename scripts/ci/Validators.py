#!/usr/bin/env python3
"""The plugin validators (.github/workflows/validators.yml), on Windows, the Mac and Linux.

    Validators.py fetch --tools DIR                 pluginval and clap-validator, pinned and checked by SHA-256
    Validators.py build-vst3-validator --tools DIR  Steinberg's validator from the VST3 SDK at JUCE's version
    Validators.py run --tools DIR --artefacts DIR --out DIR --system NAME [--au PATH]
    Validators.py summary [--fail] DIR...           the results of one or more runs, as text and as the job's summary

Every validator runs with COOLSYNTH_TEST_HOST=1 and COOLSYNTH_LIBRARY at an empty folder (GEMINI.md), so the plugin
leaves the controller, the flight log and the sample library alone. pluginval runs at strictness 10 and, if that
fails, one level lower at a time down to 5, the floor (docs/release-1.0-plan.md); the level that passes and the
tests that failed above it are reported. Its editor tests run everywhere (on Linux in Xvfb).
"""

import argparse
import hashlib
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import tarfile
import threading
import time
import urllib.request
import zipfile
from pathlib import Path

# pluginval (https://github.com/Tracktion/pluginval/releases): v1.0.4, the latest stable release (2024-12-04); the
# 2.0.0 releases are betas. Tracktion publishes no checksums and GitHub gives these older assets no digest: the
# hashes below are the ones first seen on GitHub's runners, so a changed file fails the run.
PLUGINVAL_VERSION = "v1.0.4"
PLUGINVAL = {
    "win32": ("pluginval_Windows.zip", "c08e61ce3b96db41636f8ec7e76f4c7e2c13ebdac7fa1b5a1f52b4f32ec715ab"),
    "darwin": ("pluginval_macOS.zip", "3c4c533bda0c5059eea3ddaea752d757ee2025041f0f47e6bcb0e87f6082b29f"),
    "linux": ("pluginval_Linux.zip", "c01c49d8063965c4c2dea8324468336768f5c9139e0b1caebde14c2400b55352"),
}

# clap-validator (https://github.com/free-audio/clap-validator/releases): 0.4.1, the latest (2026-07-22); its files
# carry GitHub's SHA-256 digests, pinned here.
CLAP_VALIDATOR_VERSION = "0.4.1"
CLAP_VALIDATOR = {
    "win32": ("clap-validator-0.4.1-127-g152b982-windows.zip",
              "d935c3af0a45c3911ea2e900f4aa5d6709dac82bb485f0c4ce28648ab2cd0c10"),
    "darwin": ("clap-validator-0.4.1-127-g152b982-macos-15-aarch64.zip",
               "719a0248ea431718bb7c92c8a0b9a78afa0bb23d692cf452e80973fe8b89282d"),
    "linux": ("clap-validator-0.4.1-127-g152b982-ubuntu-22.04.zip",
              "49edadcfb407ea0dd946ce418300e853fbd2660fa4b0d00e4f19ff8eef24ad90"),
}

# Steinberg's validator: JUCE's copy of the VST3 SDK (3.8.0) leaves the validator's sources out, so it is built from
# Steinberg's own repository at the same version, the commit checked.
VST3_SDK_TAG = "v3.8.0_build_66"
VST3_SDK_COMMIT = "9fad9770f2ae8542ab1a548a68c1ad1ac690abe0"
VST3_SDK_SUBMODULES = ["base", "cmake", "pluginterfaces", "public.sdk", "vstgui4"]

# Failures the owner has accepted, by tool and test name, each with its reason: shown as accepted, not failing the run.
ACCEPTED = {
    ("clap-validator", "param-default-values"): "a new plugin starts on the start sound by design (D193, D212)",
    ("clap-validator", "state-reproducibility-basic"): "a slot setting's default follows the slot's type (WP15 E1); the wrapper sends an info rescan only",
    ("clap-validator", "state-reproducibility-binary"): "a slot setting's default follows the slot's type (WP15 E1); the wrapper sends an info rescan only",
    ("clap-validator", "state-reproducibility-buffered"): "a slot setting's default follows the slot's type (WP15 E1); the wrapper sends an info rescan only",
}

PLUGINVAL_LEVELS = [10, 9, 8, 7, 6, 5]
PLUGINVAL_FLOOR = 5


def platform_key():
    if sys.platform.startswith("win"):
        return "win32"
    if sys.platform == "darwin":
        return "darwin"
    return "linux"


def exe(name):
    return name + ".exe" if platform_key() == "win32" else name


def sha256_of(path):
    digest = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def download(url, target):
    print(f"Fetching {url}", flush=True)
    request = urllib.request.Request(url, headers={"User-Agent": "validators-ci"})
    with urllib.request.urlopen(request, timeout=300) as response, open(target, "wb") as out:
        shutil.copyfileobj(response, out)


def extract(archive, dest):
    dest.mkdir(parents=True, exist_ok=True)
    if platform_key() == "darwin":
        # ditto keeps an app bundle's links and modes, which Python's zipfile drops.
        subprocess.run(["ditto", "-x", "-k", str(archive), str(dest)], check=True)
    else:
        with zipfile.ZipFile(archive) as z:
            z.extractall(dest)
    for inner in list(dest.rglob("*.tar.gz")):
        with tarfile.open(inner) as t:
            t.extractall(dest)


def find_file(root, names):
    for path in sorted(root.rglob("*")):
        if path.is_file() and path.name in names:
            return path
    return None


def fetch_checked(url, expected, target, what):
    download(url, target)
    actual = sha256_of(target)
    if expected:
        if actual != expected:
            sys.exit(f"::error::{what}: SHA-256 {actual}, expected {expected}")
        print(f"{what}: SHA-256 checked ({actual})")
    else:
        print(f"::warning::{what}: no published checksum; first seen SHA-256 {actual} (pin it in Validators.py)")
    return actual


def load_tools(tools):
    path = tools / "tools.json"
    return json.loads(path.read_text()) if path.exists() else {}


def save_tools(tools, data):
    (tools / "tools.json").write_text(json.dumps(data, indent=2))


def command_fetch(args):
    tools = Path(args.tools).resolve()
    tools.mkdir(parents=True, exist_ok=True)
    key = platform_key()
    data = load_tools(tools)

    name, expected = PLUGINVAL[key]
    archive = tools / name
    digest = fetch_checked(f"https://github.com/Tracktion/pluginval/releases/download/{PLUGINVAL_VERSION}/{name}",
                           expected, archive, f"pluginval {PLUGINVAL_VERSION} {name}")
    extract(archive, tools / "pluginval")
    binary = find_file(tools / "pluginval", {exe("pluginval")})
    if binary is None:
        sys.exit("::error::pluginval's program is not in its archive")
    binary.chmod(0o755)
    data["pluginval"] = {"path": str(binary), "version": PLUGINVAL_VERSION, "sha256": digest}

    name, expected = CLAP_VALIDATOR[key]
    archive = tools / name
    digest = fetch_checked(
        f"https://github.com/free-audio/clap-validator/releases/download/{CLAP_VALIDATOR_VERSION}/{name}",
        expected, archive, f"clap-validator {CLAP_VALIDATOR_VERSION} {name}")
    extract(archive, tools / "clap-validator")
    binary = find_file(tools / "clap-validator", {exe("clap-validator")})
    if binary is None:
        sys.exit("::error::clap-validator's program is not in its archive")
    binary.chmod(0o755)
    data["clap-validator"] = {"path": str(binary), "version": CLAP_VALIDATOR_VERSION, "sha256": digest}

    save_tools(tools, data)
    for tool in ("pluginval", "clap-validator"):
        subprocess.run([data[tool]["path"], "--version"], check=False)


def command_build_vst3_validator(args):
    tools = Path(args.tools).resolve()
    tools.mkdir(parents=True, exist_ok=True)
    sdk = tools / "vst3sdk"
    build = tools / "vst3sdk-build"
    if sdk.exists():
        shutil.rmtree(sdk)
    subprocess.run(["git", "clone", "--depth", "1", "--branch", VST3_SDK_TAG,
                    "https://github.com/steinbergmedia/vst3sdk.git", str(sdk)], check=True)
    commit = subprocess.run(["git", "-C", str(sdk), "rev-parse", "HEAD"], check=True, capture_output=True,
                            text=True).stdout.strip()
    if commit != VST3_SDK_COMMIT:
        sys.exit(f"::error::VST3 SDK {VST3_SDK_TAG} is at {commit}, expected {VST3_SDK_COMMIT}")
    print(f"VST3 SDK {VST3_SDK_TAG} at {commit}, as pinned")
    # The submodules' commits are fixed by the SDK's commit checked above.
    subprocess.run(["git", "-C", str(sdk), "submodule", "update", "--init", "--depth", "1"] + VST3_SDK_SUBMODULES,
                   check=True)

    env = dict(os.environ)
    configure = ["cmake", "-S", str(sdk), "-B", str(build),
                 "-DSMTG_ENABLE_VST3_PLUGIN_EXAMPLES=OFF", "-DSMTG_ENABLE_VST3_HOSTING_EXAMPLES=OFF",
                 "-DSMTG_ENABLE_VSTGUI_SUPPORT=OFF", "-DSMTG_RUN_VST_VALIDATOR=OFF"]
    if platform_key() != "win32":
        configure += ["-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release"]
    if platform_key() == "darwin":
        env["MACOSX_DEPLOYMENT_TARGET"] = "13.0"
    if platform_key() == "linux":
        env.setdefault("CC", "clang")
        env.setdefault("CXX", "clang++")
    subprocess.run(configure, check=True, env=env)
    subprocess.run(["cmake", "--build", str(build), "--config", "Release", "--target", "validator", "--parallel"],
                   check=True, env=env)
    binary = find_file(build, {exe("validator")})
    if binary is None:
        sys.exit("::error::the VST3 validator was not built")
    data = load_tools(tools)
    data["vst3-validator"] = {"path": str(binary), "version": f"VST3 SDK {VST3_SDK_TAG}"}
    save_tools(tools, data)
    print(f"VST3 validator: {binary}")


def run_logged(command, log_path, env, timeout_s):
    """Runs a command, its output to the console and to the log; returns (exit code or None on a timeout, output)."""
    print("$ " + " ".join(f'"{c}"' if " " in c else c for c in command), flush=True)
    lines = []
    started = time.time()
    with open(log_path, "w", encoding="utf-8", errors="replace") as log:
        process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env,
                                   stdin=subprocess.DEVNULL)

        # Read on a thread: a helper process the plugin starts (the web view's) may hold the pipe open after the
        # tool has ended, so the end of the tool, not of its output, ends the wait.
        def read():
            for raw in iter(process.stdout.readline, b""):
                line = raw.decode("utf-8", errors="replace").rstrip("\r\n")
                lines.append(line)
                print(line, flush=True)
                try:
                    log.write(line + "\n")
                except ValueError:  # the log was closed after the tool ended
                    pass

        reader = threading.Thread(target=read, daemon=True)
        reader.start()
        timed_out = False
        try:
            code = process.wait(timeout=timeout_s)
        except subprocess.TimeoutExpired:
            timed_out = True
            process.kill()
            code = process.wait()
        reader.join(15)
        if timed_out:
            log.write(f"*** stopped after {timeout_s} s\n")
            return None, lines
    print(f"(exit {code}, {time.time() - started:.0f} s)", flush=True)
    return code, lines


def signal_name(code):
    """An exit code as a reader wants it: -11 is "SIGSEGV (-11)", a plain code "exit code 3"."""
    if code < 0:
        try:
            return f"{signal.Signals(-code).name} ({code})"
        except ValueError:
            return f"signal {-code}"
    return f"exit code {code}"


def pluginval_failures(lines, code):
    """The pluginval tests that failed, by name, from JUCE's test runner output."""
    failing = []
    current = None
    last = None
    start = re.compile(r"Starting tests? in:\s*(?:.*? / )?(.+?)(?:\.\.\.)?\s*$")
    for line in lines:
        match = start.search(line)
        if match:
            current = match.group(1).strip()
            continue
        if line.startswith("Completed tests in"):
            last = current
            current = None
            continue
        # "!!! Test n failed" inside a test; "*** FAILED: Timeout ..." when a test stops answering. The closing
        # "*** FAILED" without a colon only sums up.
        if line.startswith("!!! Test") or "*** FAILED:" in line:
            name = current or "(before the first test)"
            if name not in failing:
                failing.append(name)
    # A crash or a timeout is named even beside failed tests; a plain failing exit code only when nothing else is.
    if code is None or code < 0 or (code != 0 and not failing):
        where = f", during {current}" if current else f", after {last}, the last test" if last else ""
        failing.append(f"(pluginval {'timed out' if code is None else 'ended by ' + signal_name(code)}{where})")
    return failing


def run_pluginval(tool, vst3_validator, plugin, label, out, env):
    entry = {"tool": "pluginval", "version": tool["version"], "format": label, "levels": {}}
    passed_level = None
    for level in PLUGINVAL_LEVELS:
        command = [tool["path"], "--validate-in-process", "--strictness-level", str(level),
                   "--timeout-ms", "120000", "--output-dir", str(out / f"pluginval-{label}-{level}")]
        # Not on Linux: pluginval 1.0.4 hands Steinberg's validator the .so inside the bundle there, which it refuses
        # ("is not a module directory"); the validator's own run above covers the VST3 on Linux.
        if label == "VST3" and vst3_validator and platform_key() != "linux":
            command += ["--vst3validator", vst3_validator["path"]]
        command.append(str(plugin))
        (out / f"pluginval-{label}-{level}").mkdir(parents=True, exist_ok=True)
        code, lines = run_logged(command, out / f"pluginval-{label}-{level}.log", env, 60 * 60)
        failing = pluginval_failures(lines, code)
        entry["levels"][str(level)] = {"passed": code == 0 and not failing, "failing": failing}
        if code == 0 and not failing:
            passed_level = level
            break
    entry["level"] = passed_level
    entry["passed"] = passed_level is not None and passed_level >= PLUGINVAL_FLOOR
    top = entry["levels"].get(str(PLUGINVAL_LEVELS[0]), {})
    entry["failing"] = top.get("failing", [])
    return entry


def run_clap_validator(tool, plugin, out, env):
    entry = {"tool": "clap-validator", "version": tool["version"], "format": "CLAP"}
    # One test at a time: run side by side on the Mac's three cores, three tests that take 7 to 10 s on Windows and
    # Linux passed clap-validator's 45 s limit (the first run, 2026-12-29).
    command = [tool["path"], "validate", "--json", "--hide-output", "--jobs", "1", str(plugin)]
    code, lines = run_logged(command, out / "clap-validator.json", env, 30 * 60)
    failing, warnings, counts = [], [], {}
    try:
        # The pretty-printed JSON starts at a line holding only "{" and ends at the last line holding only "}".
        first = lines.index("{")
        last = len(lines) - 1 - lines[::-1].index("}")
        data = json.loads("\n".join(lines[first:last + 1]))
        for result in data.get("results", []):
            status = result.get("status", {})
            kind = status.get("code", "?")
            counts[kind] = counts.get(kind, 0) + 1
            name = find_test_name(result.get("test"))
            detail = status.get("details") or ""
            if kind in ("failed", "crashed") and ("clap-validator", name) in ACCEPTED:
                warnings.append(f"{name}: accepted, {ACCEPTED[('clap-validator', name)]} ({detail})")
            elif kind in ("failed", "crashed"):
                failing.append(f"{name} ({kind}): {detail}".strip())
            elif kind == "warning":
                warnings.append(f"{name}: {detail}".strip())
    except (ValueError, AttributeError) as error:
        failing.append(f"(could not read clap-validator's output: {error})")
    # clap-validator's exit code counts accepted failures too: its results, read above, decide.
    if code is None:
        failing.append("(clap-validator timed out)")
    elif code != 0 and not failing and not counts.get("failed") and not counts.get("crashed"):
        failing.append(f"(clap-validator exited with {code})")
    entry.update({"passed": not failing, "failing": failing, "warnings": warnings,
                  "counts": counts, "level": "all tests"})
    return entry


def find_test_name(test):
    if isinstance(test, str):
        return test
    if isinstance(test, dict):
        if isinstance(test.get("test"), str):
            return test["test"]
        for value in test.values():
            name = find_test_name(value)
            if name:
                return name
    return "?"


def run_vst3_validator(tool, plugin, out, env):
    entry = {"tool": "Steinberg validator", "version": tool["version"], "format": "VST3", "level": "extensive (-e)"}
    code, lines = run_logged([tool["path"], "-e", str(plugin)], out / "vst3-validator.log", env, 30 * 60)
    failing = []
    for line in lines:
        match = re.search(r"Test \[(.+?)\] Failed|\[(.+?)\] Failed to (?:setup|teardown) test", line)
        if match:
            name = match.group(1) or match.group(2)
            if name not in failing:
                failing.append(name)
    summary = [line for line in lines if line.startswith("Result:")]
    if code != 0 and not failing:
        failing.append(f"(validator {'timed out' if code is None else 'exited with ' + str(code)})")
    entry.update({"passed": code == 0 and not failing, "failing": failing, "result": summary[-1] if summary else ""})
    return entry


def run_auval(out, env):
    version = subprocess.run(["sw_vers", "-productVersion"], capture_output=True, text=True).stdout.strip()
    entry = {"tool": "auval", "version": f"macOS {version}", "format": "AU", "level": "-v aumu Csyn Tcpx"}
    code, lines = run_logged(["auval", "-v", "aumu", "Csyn", "Tcpx"], out / "auval.log", env, 20 * 60)
    failing = [line.strip() for line in lines if re.search(r"\bFAIL|\bERROR", line)][:20]
    succeeded = any("AU VALIDATION SUCCEEDED" in line for line in lines)
    entry.update({"passed": code == 0 and succeeded, "failing": failing if not (code == 0 and succeeded) else []})
    return entry


def command_run(args):
    tools = load_tools(Path(args.tools).resolve())
    artefacts = Path(args.artefacts).resolve()
    out = Path(args.out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    empty_library = out / "empty-library"
    empty_library.mkdir(exist_ok=True)
    env = dict(os.environ)
    env["COOLSYNTH_TEST_HOST"] = "1"
    env["COOLSYNTH_LIBRARY"] = str(empty_library)

    vst3 = artefacts / "VST3" / "CoolSynth.vst3"
    clap = artefacts / "CLAP" / "CoolSynth.clap"
    results = {"system": args.system, "entries": [], "notes": args.note or []}

    def guarded(label, run):
        print(f"::group::{label}", flush=True)
        try:
            entry = run()
        except Exception as error:  # a tool that cannot start is a failure, and the others still run
            entry = {"tool": label, "format": "", "version": "", "passed": False, "failing": [repr(error)]}
        print("::endgroup::", flush=True)
        results["entries"].append(entry)
        (out / "results.json").write_text(json.dumps(results, indent=2))

    vst3_validator = tools.get("vst3-validator")
    if vst3_validator:
        guarded("Steinberg validator on the VST3", lambda: run_vst3_validator(vst3_validator, vst3, out, env))
    else:
        results["notes"].append("Steinberg's validator was not built: it did not run")
    guarded("pluginval on the VST3",
            lambda: run_pluginval(tools["pluginval"], vst3_validator, vst3, "VST3", out, env))
    if args.au:
        guarded("auval on the Audio Unit", lambda: run_auval(out, env))
        guarded("pluginval on the Audio Unit",
                lambda: run_pluginval(tools["pluginval"], None, Path(args.au), "AU", out, env))
    guarded("clap-validator on the CLAP", lambda: run_clap_validator(tools["clap-validator"], clap, out, env))
    (out / "results.json").write_text(json.dumps(results, indent=2))


def describe(entry):
    if entry.get("tool") == "pluginval":
        level = entry.get("level")
        if level == PLUGINVAL_LEVELS[0]:
            state = "passed at strictness 10"
        elif level:
            state = f"passed at strictness {level}, failed above it"
        else:
            state = f"FAILED at every level down to {PLUGINVAL_FLOOR}"
    else:
        state = "passed" if entry.get("passed") else "FAILED"
        if entry.get("level"):
            state += f" ({entry['level']})"
    return state


def command_summary(args):
    runs = []
    for folder in args.folders:
        for path in sorted(Path(folder).rglob("results.json")):
            runs.append(json.loads(path.read_text()))
    if not runs:
        print("No results found")
        sys.exit(1)
    text, markdown, failed = [], ["## Plugin validators", ""], False
    for run in runs:
        text.append(run["system"])
        markdown.append(f"### {run['system']}")
        for note in run.get("notes", []):
            text.append(f"  note: {note}")
            markdown.append(f"- note: {note}")
        for entry in run["entries"]:
            line = f"{entry.get('format', '')} {entry['tool']} {entry.get('version', '')}: {describe(entry)}"
            text.append("  " + line)
            markdown.append(f"- {line}")
            failing = entry.get("failing") or []
            if failing:
                heading = "failing at strictness 10" if entry["tool"] == "pluginval" else "failing"
                text.append(f"    {heading}: " + "; ".join(failing))
                markdown.append(f"  - {heading}: " + "; ".join(f"`{f}`" for f in failing))
            if entry["tool"] == "pluginval":
                for level, result in entry.get("levels", {}).items():
                    if level != str(PLUGINVAL_LEVELS[0]) and result.get("failing"):
                        text.append(f"    failing at strictness {level}: " + "; ".join(result["failing"]))
                        markdown.append(f"  - failing at strictness {level}: "
                                        + "; ".join(f"`{f}`" for f in result["failing"]))
            for warning in entry.get("warnings", []):
                text.append(f"    warning: {warning}")
                markdown.append(f"  - warning: {warning}")
            if entry.get("counts"):
                text.append("    " + ", ".join(f"{k} {v}" for k, v in sorted(entry["counts"].items())))
            if entry.get("result"):
                text.append("    " + entry["result"])
            if not entry.get("passed"):
                failed = True
        text.append("")
        markdown.append("")
    print("\n".join(text))
    summary_file = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary_file:
        with open(summary_file, "a", encoding="utf-8") as f:
            f.write("\n".join(markdown) + "\n")
    if args.fail and failed:
        print("::error::a validator failed (see above)")
        sys.exit(1)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("fetch")
    p.add_argument("--tools", required=True)
    p = sub.add_parser("build-vst3-validator")
    p.add_argument("--tools", required=True)
    p = sub.add_parser("run")
    p.add_argument("--tools", required=True)
    p.add_argument("--artefacts", required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--system", required=True)
    p.add_argument("--au")
    p.add_argument("--note", action="append")
    p = sub.add_parser("summary")
    p.add_argument("--fail", action="store_true")
    p.add_argument("folders", nargs="+")
    args = parser.parse_args()
    {"fetch": command_fetch, "build-vst3-validator": command_build_vst3_validator, "run": command_run,
     "summary": command_summary}[args.command](args)


if __name__ == "__main__":
    main()
