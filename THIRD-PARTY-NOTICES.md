# Third-party notices

PS5 File Type is Copyright (C) 2026 hosantosh, under the GNU General Public License, version 3 or later ([LICENSE](LICENSE)).
It contains the work of others listed here. Their notices stay with them.

## Inside the built ELFs

**ps5-payload-sdk v0.50**, https://github.com/ps5-payload-dev/sdk
Its start-up code (`crt1.o`) and two parts of its C library (`dlfcn`, `syscalls`) are linked in.
Copyright (C) 2023-2026 John Törnblom. GNU General Public License, version 3 or later. Source: the link above; tag v0.50; since File Type 1.9 the start-up code is from commit `ca939c8`.

**musl** (`gmtime`, as included in the SDK's C library), https://musl.libc.org

```
Copyright © 2005-2020 Rich Felker, et al.

Permission is hereby granted, free of charge, to any person obtaining
a copy of this software and associated documentation files (the
"Software"), to deal in the Software without restriction, including
without limitation the rights to use, copy, modify, merge, publish,
distribute, sublicense, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to
the following conditions:

The above copyright notice and this permission notice shall be
included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
```

## Adapted in the source

| File here | From | Notice |
|---|---|---|
| `src/plat_ps5.c`: process list, message format | [elfldr](https://github.com/ps5-payload-dev/elfldr) | Copyright (C) 2024 John Törnblom, GPLv3 or later |
| `src/icon.c`: installing the icon | [Payload Manager](https://github.com/itsPLK/ps5-payload-manager), after [ftpsrv](https://github.com/ps5-payload-dev/ftpsrv) by John Törnblom | GPLv3; ftpsrv GPLv3 or later |

## Not included

No program of another author is in this repository or its releases: not elfldr, kstuff, ShadowMount+, Payload Manager or any other payload.
Get them from their own pages. The packages that File Type names for each file type are only linked; each has its own licence and author. The console's own libraries are only named, not copied. The files the tests use are made by `tests/make_samples.py`.
