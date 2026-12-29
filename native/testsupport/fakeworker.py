"""Protocol fixture for native worker tests. It needs no downloaded model."""
import argparse
import json
import os
import sys


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--model", default="small")
    parser.add_argument("--device", default="cpu")
    parser.add_argument("--compute-type", default="int8")
    parser.add_argument("--cpu-threads", type=int, default=4)
    parser.add_argument("--language", default="auto")
    parser.add_argument("--download", action="store_true")
    args = parser.parse_args()
    if args.download:
        print("fake-model-" + args.model)
        return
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


if __name__ == "__main__":
    main()
