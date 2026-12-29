"""Local Whisper worker. JSON lines on stdin/stdout; logs on stderr."""
import argparse
import json
import sys
import os
from contextlib import redirect_stdout


def main():
    if hasattr(sys.stdin, "reconfigure"):
        sys.stdin.reconfigure(encoding="utf-8")
    if hasattr(sys.stderr, "reconfigure"):
        sys.stderr.reconfigure(encoding="utf-8", errors="replace")
    parser = argparse.ArgumentParser()
    parser.add_argument("--model", default="small")
    parser.add_argument("--device", default="cpu")
    parser.add_argument("--compute-type", default="int8")
    parser.add_argument("--cpu-threads", type=int, default=4)
    parser.add_argument("--language", default="auto")
    parser.add_argument("--download", action="store_true")
    args = parser.parse_args()
    protocol = sys.stdout
    if not args.download:
        os.environ["HF_HUB_OFFLINE"] = "1"
    with redirect_stdout(sys.stderr):
        from faster_whisper import WhisperModel, download_model
        if args.download:
            print(download_model(args.model))
            return
        model = WhisperModel(
            args.model, device=args.device, compute_type=args.compute_type,
            cpu_threads=args.cpu_threads, local_files_only=True,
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
                    vad_filter=True, beam_size=5,
                    condition_on_previous_text=False,
                )
                pieces = [{"start": s.start, "end": s.end, "text": s.text.strip()} for s in segments]
            result = {"id": request_id, "text": " ".join(s["text"] for s in pieces),
                      "language": info.language, "segments": pieces}
        except Exception as exc:
            result = {"id": request_id, "error": str(exc)}
        print(json.dumps(result, ensure_ascii=True), file=protocol, flush=True)


if __name__ == "__main__":
    main()
