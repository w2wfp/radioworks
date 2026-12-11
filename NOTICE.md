# W2WFP RadioWorks — firmware and CPS for the Baofeng DM-32UV

**W2WFP RadioWorks** is a modified edition of **RadioFoundry** (https://radiofoundry.org,
https://github.com/radiofoundry/radiofoundry), open firmware and a Codeplug Editor for DMR radios. It changes the
radio and its programming software to work the way a Kenwood KPG-D1/D3 personality-mode fleet does.

It is not affiliated with or endorsed by the RadioFoundry project, Baofeng or JVCKENWOOD. "KPG" and "Kenwood" are used
only to describe the workflow it follows.

## Licenses

- **RadioFoundry:** Copyright (c) 2026 The RadioFoundry Authors. MIT License: see `LICENSE`. Its authors are listed in
  `AUTHORS` and `CONTRIBUTORS`; third-party code it includes (FreeRTOS, TinyUSB, ST's and Arm's drivers) is listed in
  `LICENSES/` and `platform/*/THIRD_PARTY` with each license.
- **ISC-licensed parts of the firmware:** the Motorola Basic Privacy key table (`core/dmr/dmrPrivacy.c`), Copyright
  (C) 2010 DSD Author, as carried by DSD-FME (https://github.com/lwvmobile/dsd-fme); and the P25 voice decoder's
  dequantizer and tables (`core/mbe/imbe_dec.c`, `imbe_tab.c`), from mbelib 1.3.0, Copyright (C) 2010 mbelib Author.
  Both under the ISC License (`LICENSES/ISC.txt`):

  > Permission to use, copy, modify, and/or distribute this software for any purpose with or without fee is hereby
  > granted, provided that the above copyright notice and this permission notice appear in all copies.
  >
  > THE SOFTWARE IS PROVIDED "AS IS" AND ISC DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED
  > WARRANTIES OF MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL ISC BE LIABLE FOR ANY SPECIAL, DIRECT, INDIRECT, OR
  > CONSEQUENTIAL DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION OF
  > CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS
  > SOFTWARE.
- **The W2WFP RadioWorks changes:** Copyright (c) 2026 W2WFP RadioWorks. Released under the same MIT License.
  They are described in `docs/spec/w2wfp.md`.
- **W2WFP RadioWorks CPS** (the Windows program) is built with Electron (MIT License), which includes Chromium and its
  licenses (see the program's `LICENSES.chromium.html`).

## Voice codec

The radio's AMBE voice codec is not part of this software and is never distributed with it. The flasher takes it
from the radio's own stock firmware file, on your computer, as RadioFoundry's does.

## Regulatory

Firmware changes are your responsibility to operate within your license. Scramblers and encryption are not permitted
on amateur frequencies. Equipment authorization for business or public-safety services may not cover modified firmware:
check before using it there.
