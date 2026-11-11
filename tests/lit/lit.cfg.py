"""lit configuration for the TGVC behavioural tests.

The driver is the unit under test, so the only input is the path to the binary
built by this tree. It is passed by CTest as -Dtgvc_bin=<path>.
"""

import os

import lit.formats

config.name = "tgvc"
config.test_format = lit.formats.ShTest()
config.suffixes = [".test"]
config.test_source_root = os.path.dirname(__file__)
config.test_exec_root = config.test_source_root

tgvc_bin = lit_config.params.get("tgvc_bin")
if not tgvc_bin:
    lit_config.fatal("pass -Dtgvc_bin=<path to the tgvc binary>")

config.substitutions.append(("%tgvc", tgvc_bin))
