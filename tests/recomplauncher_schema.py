"""usage: recomplauncher_schema.py SCHEMA.json FILE.json
Checks a file against RecompLauncher's JSON schema (draft-07), with the keywords that schema uses; any other keyword that restricts a value stops the check
(so a newer schema is never passed by ignoring what it says). Python standard library only."""
import json
import re
import sys

NOTES = {"$schema", "$id", "title", "description", "default", "examples", "id"}
USED = {"type", "required", "properties", "additionalProperties", "items", "pattern", "enum", "const", "minItems", "maxItems", "minLength",
        "minimum", "$ref", "if", "then", "else", "not", "anyOf", "allOf", "propertyNames", "uniqueItems", "definitions", "format"}
TYPES = {"object": dict, "array": list, "string": str, "boolean": bool, "null": type(None)}


def kind_ok(value, name):
    if name == "integer":
        return isinstance(value, int) and not isinstance(value, bool)
    if name == "number":
        return isinstance(value, (int, float)) and not isinstance(value, bool)
    if name in ("string", "object", "array", "null"):
        return isinstance(value, TYPES[name])
    return isinstance(value, bool) if name == "boolean" else False


def check(value, schema, root, where, errors):
    if "$ref" in schema:
        target = root
        for part in schema["$ref"].lstrip("#/").split("/"):
            target = target[part]
        check(value, target, root, where, errors)
    if isinstance(schema.get("properties"), dict) is False and "properties" in schema:
        raise SystemExit("properties is not an object at " + where)
    for key in schema:
        # a property NAMED like a note ("id", "default"...) lives under "properties": only schema keywords are looked at here
        if key not in USED and key not in NOTES and key not in ("properties", "enum", "const", "items", "required", "pattern"):
            raise SystemExit("the schema uses a keyword this check does not know: %s (at %s)" % (key, where))
    t = schema.get("type")
    if t is not None and not any(kind_ok(value, n) for n in (t if isinstance(t, list) else [t])):
        return errors.append("%s: not a %s" % (where, t))
    if "const" in schema and value != schema["const"]:
        errors.append("%s: not %r" % (where, schema["const"]))
    if "enum" in schema and value not in schema["enum"]:
        errors.append("%s: %r is not one of %r" % (where, value, schema["enum"]))
    if isinstance(value, str):
        if "pattern" in schema and re.search(schema["pattern"], value) is None:
            errors.append("%s: %r does not match %s" % (where, value, schema["pattern"]))
        if len(value) < schema.get("minLength", 0):
            errors.append("%s: too short" % where)
    if isinstance(value, (int, float)) and not isinstance(value, bool) and "minimum" in schema and value < schema["minimum"]:
        errors.append("%s: under %s" % (where, schema["minimum"]))
    if isinstance(value, list):
        if len(value) < schema.get("minItems", 0) or len(value) > schema.get("maxItems", 1 << 30):
            errors.append("%s: %d items" % (where, len(value)))
        if schema.get("uniqueItems") and len({json.dumps(v, sort_keys=True) for v in value}) != len(value):
            errors.append("%s: repeated items" % where)
        if "items" in schema:
            for i, v in enumerate(value):
                check(v, schema["items"], root, "%s[%d]" % (where, i), errors)
    if isinstance(value, dict):
        props = schema.get("properties", {})
        for name in schema.get("required", []):
            if name not in value:
                errors.append("%s: lacks %s" % (where, name))
        if "propertyNames" in schema:
            for name in value:
                check(name, schema["propertyNames"], root, where + "{" + name + "}", errors)
        for name, v in value.items():
            if name in props:
                check(v, props[name], root, where + "." + name, errors)
            elif schema.get("additionalProperties") is False:
                errors.append("%s: %s is not allowed here" % (where, name))
            elif isinstance(schema.get("additionalProperties"), dict):
                check(v, schema["additionalProperties"], root, where + "." + name, errors)
    if "anyOf" in schema and not any(not sub_errors(value, s, root, where) for s in schema["anyOf"]):
        errors.append("%s: matches none of anyOf" % where)
    for sub in schema.get("allOf", []):
        check(value, sub, root, where, errors)
    if "not" in schema and not sub_errors(value, schema["not"], root, where):
        errors.append("%s: matches a schema it must not" % where)
    if "if" in schema:
        branch = "then" if not sub_errors(value, schema["if"], root, where) else "else"
        if branch in schema:
            check(value, schema[branch], root, where, errors)


def sub_errors(value, schema, root, where):
    found = []
    check(value, schema, root, where, found)
    return found


def main():
    schema = json.load(open(sys.argv[1], encoding="utf-8"))
    data = json.load(open(sys.argv[2], encoding="utf-8"))
    errors = []
    check(data, schema, schema, "$", errors)
    for e in errors:
        print(e, file=sys.stderr)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
