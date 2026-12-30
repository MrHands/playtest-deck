"""Local Whisper worker. JSON lines on stdin/stdout; logs on stderr."""
import argparse
import difflib
import json
import os
import re
import sys
from contextlib import redirect_stdout


def _normalize_text(value):
    lowered = value.lower()
    cleaned = re.sub(r"[^a-z0-9 ]+", " ", lowered)
    return " ".join(cleaned.split())


def _tolerant_match(actual, expected):
    expected_norm = _normalize_text(expected)
    if not expected_norm:
        return True
    actual_norm = _normalize_text(actual)
    ratio = difflib.SequenceMatcher(None, actual_norm, expected_norm).ratio()
    expected_words = expected_norm.split()
    actual_words = set(actual_norm.split())
    covered = sum(1 for word in expected_words if word in actual_words)
    coverage = covered / max(1, len(expected_words))
    return ratio >= 0.6 and coverage >= 0.6


def _emit(payload, exit_code=0):
    print(json.dumps(payload, ensure_ascii=True), flush=True)
    return exit_code


def main():
    if hasattr(sys.stdin, "reconfigure"):
        sys.stdin.reconfigure(encoding="utf-8")
    if hasattr(sys.stderr, "reconfigure"):
        sys.stderr.reconfigure(encoding="utf-8", errors="replace")
    parser = argparse.ArgumentParser()
    parser.add_argument("--mode", choices=["infer", "probe", "runtime", "install"], default="infer")
    parser.add_argument("--model", default="small")
    parser.add_argument("--device", default="cpu")
    parser.add_argument("--compute-type", default="int8")
    parser.add_argument("--cpu-threads", type=int, default=4)
    parser.add_argument("--language", default="auto")
    parser.add_argument("--download", action="store_true")
    parser.add_argument("--fixture", default="")
    parser.add_argument("--expected", default="")
    parser.add_argument("--destination", default="")
    parser.add_argument("--revision", default="")
    args = parser.parse_args()
    protocol = sys.stdout

    if args.download:
        os.environ.pop("HF_HUB_OFFLINE", None)
        with redirect_stdout(sys.stderr):
            from faster_whisper import download_model

            print(download_model(args.model))
        return 0

    if args.mode == "runtime":
        try:
            with redirect_stdout(sys.stderr):
                import faster_whisper
                import av

            return _emit(
                {
                    "mode": "runtime",
                    "ok": True,
                    "fasterWhisper": getattr(faster_whisper, "__version__", "unknown"),
                    "av": getattr(av, "__version__", "unknown"),
                    "python": "%d.%d.%d" % sys.version_info[:3],
                },
                0,
            )
        except Exception as exc:
            return _emit(
                {"mode": "runtime", "ok": False, "stage": "import", "error": str(exc)}, 2
            )

    if args.mode == "install":
        os.environ.pop("HF_HUB_OFFLINE", None)
        try:
            if not args.destination:
                raise ValueError("--destination is required for install mode")
            with redirect_stdout(sys.stderr):
                from huggingface_hub import snapshot_download

            os.makedirs(args.destination, exist_ok=True)
            with redirect_stdout(sys.stderr):
                snapshot_download(
                    repo_id=args.model,
                    revision=args.revision or None,
                    local_dir=args.destination,
                )
            return _emit(
                {
                    "mode": "install",
                    "ok": True,
                    "model": args.model,
                    "revision": args.revision,
                    "destination": args.destination,
                },
                0,
            )
        except Exception as exc:
            return _emit(
                {"mode": "install", "ok": False, "stage": "download", "error": str(exc)}, 6
            )

    os.environ["HF_HUB_OFFLINE"] = "1"
    if args.mode == "probe":
        if not args.fixture:
            return _emit(
                {
                    "mode": "probe",
                    "ok": False,
                    "stage": "arguments",
                    "error": "--fixture is required for probe mode",
                    "exitReason": "argument",
                },
                1,
            )
        if not os.path.isfile(args.fixture):
            return _emit(
                {
                    "mode": "probe",
                    "ok": False,
                    "stage": "fixture",
                    "error": "Fixture audio not found: " + args.fixture,
                    "exitReason": "fixture",
                },
                4,
            )
    try:
        with redirect_stdout(sys.stderr):
            from faster_whisper import WhisperModel
    except Exception as exc:
        return _emit(
            {
                "mode": args.mode,
                "ok": False,
                "stage": "import",
                "error": str(exc),
                "exitReason": "runtime",
            },
            2,
        )

    try:
        with redirect_stdout(sys.stderr):
            model = WhisperModel(
                args.model,
                device=args.device,
                compute_type=args.compute_type,
                cpu_threads=args.cpu_threads,
                local_files_only=True,
            )
    except Exception as exc:
        return _emit(
            {
                "mode": args.mode,
                "ok": False,
                "stage": "model",
                "error": str(exc),
                "exitReason": "model",
            },
            3,
        )

    if args.mode == "probe":
        try:
            with redirect_stdout(sys.stderr):
                segments, info = model.transcribe(
                    args.fixture,
                    language=None if args.language == "auto" else args.language,
                    vad_filter=True,
                    beam_size=5,
                    condition_on_previous_text=False,
                )
                pieces = [
                    {"start": s.start, "end": s.end, "text": s.text.strip()}
                    for s in segments
                ]
            text = " ".join(piece["text"] for piece in pieces)
        except Exception as exc:
            return _emit(
                {
                    "mode": "probe",
                    "ok": False,
                    "stage": "decode",
                    "error": str(exc),
                    "exitReason": "decode",
                },
                4,
            )
        matched = _tolerant_match(text, args.expected)
        if not matched:
            return _emit(
                {
                    "mode": "probe",
                    "ok": False,
                    "stage": "match",
                    "error": "Expected phrase was not matched",
                    "exitReason": "match",
                    "text": text,
                    "language": info.language,
                    "model": args.model,
                    "device": args.device,
                    "computeType": args.compute_type,
                },
                5,
            )
        return _emit(
            {
                "mode": "probe",
                "ok": True,
                "text": text,
                "language": info.language,
                "model": args.model,
                "device": args.device,
                "computeType": args.compute_type,
                "exitReason": "",
            },
            0,
        )

    for line in sys.stdin:
        request_id = None
        try:
            request = json.loads(line)
            request_id = request["id"]
            with redirect_stdout(sys.stderr):
                segments, info = model.transcribe(
                    request["audio"],
                    language=None if args.language == "auto" else args.language,
                    initial_prompt=request.get("prompt") or None,
                    vad_filter=True,
                    beam_size=5,
                    condition_on_previous_text=False,
                )
                pieces = [
                    {"start": s.start, "end": s.end, "text": s.text.strip()}
                    for s in segments
                ]
            result = {
                "id": request_id,
                "text": " ".join(piece["text"] for piece in pieces),
                "language": info.language,
                "segments": pieces,
            }
        except Exception as exc:
            result = {"id": request_id, "error": str(exc)}
        print(json.dumps(result, ensure_ascii=True), file=protocol, flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
