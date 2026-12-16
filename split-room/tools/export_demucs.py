"""Export an HTDemucs graph and verify Split Room's tensor contract."""

import argparse
from pathlib import Path

import onnxruntime as ort
from demucs_onnx.export import export_to_onnx


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="Local output, typically Models/split-room.onnx")
    parser.add_argument("--model", default="htdemucs", choices=("htdemucs", "htdemucs_6s"))
    args = parser.parse_args()
    if args.output.suffix.lower() != ".onnx":
        parser.error("output must end in .onnx")
    args.output.parent.mkdir(exist_ok=True, parents=True)
    export_to_onnx(args.model, args.output)

    session = ort.InferenceSession(str(args.output), providers=["CPUExecutionProvider"])
    inputs, outputs = session.get_inputs(), session.get_outputs()
    expected_stems = 6 if args.model.endswith("_6s") else 4
    valid = len(inputs) == len(outputs) == 1
    if valid:
        shape = inputs[0].shape
        valid = (
            inputs[0].type == outputs[0].type == "tensor(float)"
            and len(shape) == 3 and shape[:2] == [1, 2]
            and isinstance(shape[2], int) and 1024 <= shape[2] <= 441000
            and outputs[0].shape == [1, expected_stems, 2, shape[2]]
        )
    if not valid:
        raise SystemExit("Graph shape or type is incompatible. See the Split Room model contract.")
    print(f"Verified {args.output}: {inputs[0].shape} -> {outputs[0].shape}")


if __name__ == "__main__":
    main()
