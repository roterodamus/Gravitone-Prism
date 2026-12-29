# SPDX-License-Identifier: GPL-3.0-only
from release_version import next_version

assert next_version(["v1.0.0-beta.1"]) == "1.0.0"
assert next_version(["v1.0.10", "v1.0.9"]) == "1.0.11"
assert next_version(["v1.0.99"]) == "1.1.0"
assert next_version(["v1.99.99"]) == "2.0.0"
try:
    next_version(["v99.99.99"])
except ValueError:
    pass
else:
    raise AssertionError("version overflow")
