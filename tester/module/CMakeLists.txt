# SPDX-License-Identifier: MIT
if(CONFIG_CODEKEEB_TESTER)
  target_sources(app PRIVATE src/tester_core.c src/tester.c)
endif()
