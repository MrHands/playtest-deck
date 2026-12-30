"""Protocol fixture for native worker tests. It needs no downloaded model."""
import argparse
import json
import os
import sys


def emit(payload, code=0):
    print(json.dumps(payload, ensure_ascii=True), flush=True)
    return code


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--mode", default="infer")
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
    if args.download:
        print("fake-model-" + args.model)
        return 0
    if args.mode == "runtime":
        if os.environ.get("FAKE_WORKER_RUNTIME_FAIL"):
            return emit(
                {
                    "mode": "runtime",
                    "ok": False,
                    "stage": "import",
                    "error": "simulated missing runtime dependency",
                },
                2,
            )
        return emit(
            {
                "mode": "runtime",
                "ok": True,
                "fasterWhisper": "fake-1.0",
                "av": "fake-1.0",
                "python": "3.12.0",
            },
            0,
        )
    if args.mode == "install":
        return emit(
            {
                "mode": "install",
                "ok": True,
                "model": args.model,
                "revision": args.revision,
                "destination": args.destination,
            },
            0,
        )
    if args.mode == "probe":
        import time

        sleep_ms = os.environ.get("FAKE_WORKER_SLEEP_MS", "")
        if sleep_ms:
            time.sleep(float(sleep_ms) / 1000.0)
        if args.compute_type not in ("int8", "int8_float32", "float16", "float32"):
            return emit(
                {
                    "mode": "probe",
                    "ok": False,
                    "stage": "model",
                    "error": "Unsupported compute type: " + args.compute_type,
                    "exitReason": "model",
                },
                3,
            )
        failure = os.environ.get("FAKE_WORKER_PROBE_FAIL", "")
        if failure == "runtime":
            return emit(
                {
                    "mode": "probe",
                    "ok": False,
                    "stage": "import",
                    "error": "simulated import failure",
                    "exitReason": "runtime",
                },
                2,
            )
        if failure == "model":
            return emit(
                {
                    "mode": "probe",
                    "ok": False,
                    "stage": "model",
                    "error": "simulated model load failure",
                    "exitReason": "model",
                },
                3,
            )
        if failure == "decode":
            return emit(
                {
                    "mode": "probe",
                    "ok": False,
                    "stage": "decode",
                    "error": "simulated decode failure",
                    "exitReason": "decode",
                },
                4,
            )
        if failure == "match":
            return emit(
                {
                    "mode": "probe",
                    "ok": False,
                    "stage": "match",
                    "error": "simulated match failure",
                    "exitReason": "match",
                },
                5,
            )
        if not args.fixture or not os.path.isfile(args.fixture):
            return emit(
                {
                    "mode": "probe",
                    "ok": False,
                    "stage": "fixture",
                    "error": "fixture missing",
                    "exitReason": "fixture",
                },
                4,
            )
        text = args.expected or "fixture"
        if isinstance(args.expected, str) and args.expected.startswith("__"):
            text = "fake spoken phrase"
        return emit(
            {
                "mode": "probe",
                "ok": True,
                "text": text,
                "language": args.language if args.language != "auto" else "en",
                "model": args.model,
                "device": args.device,
                "computeType": args.compute_type,
                "exitReason": "",
            },
            0,
        )
    for line in sys.stdin:
        try:
            request = json.loads(line)
        except Exception:
            continue
        request_id = request.get("id")
        audio = str(request.get("audio") or "")
        prompt = str(request.get("prompt") or "")
        if prompt == "__CRASH__":
            print("fake worker crash requested", file=sys.stderr, flush=True)
            sys.exit(2)
        if prompt == "__ERROR__":
            print(
                json.dumps(
                    {
                        "id": request_id,
                        "error": "Offline model is not available: " + args.model,
                    },
                    ensure_ascii=True,
                ),
                flush=True,
            )
            continue
        if prompt == "__MALFORMED__":
            print("not-json", flush=True)
        if prompt == "__NO_SEGMENTS__":
            print(json.dumps({"id": request_id, "text": "missing segments"}), flush=True)
            continue
        text = "Fake transcript: " + os.path.basename(audio)
        if prompt:
            text += " | " + prompt
        language = args.language if args.language != "auto" else "en"
        print(
            json.dumps(
                {
                    "id": request_id,
                    "text": text,
                    "language": language,
                    "segments": [{"start": 0.0, "end": 1.0, "text": text}],
                },
                ensure_ascii=True,
            ),
            flush=True,
        )
    return 0


if __name__ == "__main__":
    sys.exit(main())
