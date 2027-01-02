# Third-Party Components and Licenses

This document lists the third-party components redistributed with Sonar and
their license / redistribution obligations. Full license texts live in
`deps/projectm4/licenses/`.

## projectM 4 (visualization engine)

- **Files:** `deps/projectm4/bin/projectM-4.dll`, `deps/projectm4/lib/projectM-4.lib`
- **License:** GNU Lesser General Public License v2.1 or later (LGPL-2.1+)
- **Copyright:** Copyright (C)2003-2024 projectM Team
- **License texts:**
  - `deps/projectm4/licenses/projectM-LICENSE.txt` (upstream header notice)
  - `deps/projectm4/licenses/LGPL-2.1.txt` (full license text)
- **Upstream source:** https://github.com/projectM-visualizer/projectM
- **Redistribution notes:** Sonar ships unmodified, dynamically linked
  prebuilt binaries. LGPL-2.1 permits redistribution of unmodified libraries
  provided the license text is included (done here) and the corresponding
  library source code remains available (public upstream repository above).
  Sonar does not modify projectM and does not link it statically.

## GLEW 2.2.0 (OpenGL Extension Wrangler Library)

- **Files:** `deps/projectm4/bin/glew.dll`, `deps/projectm4/lib/glew.lib`
- **License:** GLEW License (BSD 3-Clause style)
- **Copyright:** Copyright (C) 2002-2007 Milan Ikits, Marcelo E. Magallon and
  Lev Povalahev (additional notices are part of the full text)
- **License text:** `deps/projectm4/licenses/GLEW-LICENSE.txt`
- **Upstream source:** https://github.com/nigels-com/glew (v2.2.0)
- **Redistribution notes:** Unmodified prebuilt binaries. The required
  copyright notice, condition list and disclaimer are reproduced in the
  included license text, satisfying the binary-redistribution condition.

## Bundled visualization presets

- **Files:** `assets/projectM/presets/*.milk` (12 presets)
- **License:** distributed under CC0 1.0 (public-domain dedication) by their
  respective authors; redistribution is permitted without restriction.

## Sonar original assets

Shaders (`assets/shaders/*.frag` and the compiled `*.qsb`), theme images,
the application icon and the startup sound under `assets/` are original
Sonar project assets and are not covered by the third-party notices above.
The 14 PNG files under `references/icons-modes/` (theme-identity artwork
and the brand emblem, compiled into the Qt resources by `CMakeLists.txt`)
are likewise original Sonar assets.