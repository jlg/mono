"""Validate shared v1 fixtures offline with the project virtual environment."""

import json
from pathlib import Path

from jsonschema import Draft202012Validator, FormatChecker, ValidationError, validators

ROOT = Path(__file__).resolve().parents[1] / "protocol/v1"
LIMITS = {"dashboard": 2048, "agenda": 4096, "hourly": 2048,
          "settings": 1024, "ack": 128, "error": 256, "auth": 256}


# json.loads decodes decimal points and exponents as floats, even for 7.0.
# Restrict only schema-defined integers so unknown fields remain compatible.
ProtocolValidator = validators.extend(
    Draft202012Validator,
    type_checker=Draft202012Validator.TYPE_CHECKER.redefine(
        "integer", lambda checker, value: type(value) is int
    ),
)


def check_examples(directory, validators, valid):
    seen = set()
    files = sorted((ROOT / directory).glob("*.json"))
    for path in files:
        name = path.name.split(".")[0]
        validator = validators[name]
        data = json.loads(path.read_bytes())
        if valid:
            try:
                validator.validate(data)
                validator.validate({**data, "futureField": {"extra": 1.5}})
            except ValidationError as exc:
                raise ValueError(f"{path.name} failed validation") from exc
            size = len(json.dumps(data, ensure_ascii=False, separators=(",", ":"),
                                  allow_nan=False).encode())
            if size > LIMITS[name]:
                raise ValueError(f"{path.name} exceeds {LIMITS[name]} bytes")
        elif validator.is_valid(data):
            raise ValueError(f"{path.name} should fail validation")
        seen.add(name)
    if missing := validators.keys() - seen:
        raise ValueError(f"Missing {directory} for {sorted(missing)}")
    print(f"Checked {len(files)} fixtures in {directory}")


def main():
    schema = json.loads((ROOT / "schema.json").read_bytes())
    Draft202012Validator.check_schema(schema)
    formats = FormatChecker(["date", "date-time"])
    validators = {
        name: ProtocolValidator({**schema, "$ref": f"#/$defs/{name}"},
                                format_checker=formats)
        for name in LIMITS
    }
    check_examples("examples", validators, True)
    check_examples("invalid", validators, False)


if __name__ == "__main__":
    main()
