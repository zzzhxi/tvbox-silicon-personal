# verblib (Philip Bennefall)

Vendored verbatim from https://github.com/blastbay/verblib at
`362615009de136c1daf4acaddc5015e72370c6b4`. Use under upstream's
MIT No Attribution option (see LICENSE). Based on the public-domain
Freeverb by Jezar at Dreampoint. No downloadable assets or code at runtime.

Included privately by Sources/TVMedia/MusicSound.c. The host uses stereo or
mono wet-only processing, raises the fixed buffer multiplier to 5 to accommodate
192 kHz, and owns the mix ramp, filtering and transport resets. The public
TVMedia module does not expose verblib.
