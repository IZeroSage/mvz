"""Cross-check sound bank keys, rendered PCM and imported files after rebuilding."""
from pathlib import Path
import re
import wave

import numpy as np


root = Path(__file__).resolve().parents[2]
source = (root / "Source/MVZ/Audio/MVZAudio.cpp").read_text()
events = re.findall(r'\{ TEXT\("(\w+)"\),\s*(\d+),', source)
assert events, "Audio cue table not found"
expected = {f"SW_{key}_{i:02d}" for key, count in events for i in range(1, int(count)+1)}
actual = {p.stem for p in (root / "Content/MVZ/Audio").glob("SW_*.uasset")}
assert expected == actual, expected ^ actual
loops = {"SW_Vigil_01": 48, "SW_Procession_01": 48, "SW_NightWind_01": 19}
horizon = "SW_HorizonSequence_01"
for name in sorted(expected):
    with wave.open(str(root / "Saved/AudioSource" / f"{name}.wav")) as sample:
        rate, frames = sample.getframerate(), sample.getnframes()
        channels = sample.getnchannels()
        assert rate == 24000 and sample.getsampwidth() == 2, name
        assert channels == (2 if name in loops or name == horizon else 1), name
        data = np.frombuffer(sample.readframes(frames), dtype="<i2").astype(float).reshape(-1,channels)
        assert .2 < np.abs(data).max()/32768 < (1.0 if name == horizon else .95), name
        if name in loops:
            assert frames == loops[name]*rate, name
            assert np.abs(data[0]-data[-1]).max() < np.abs(np.diff(data,axis=0)).max(), name
        if name == horizon:
            assert frames == 13*rate and .2 < np.corrcoef(data.T)[0,1] < .99, name
            assert np.max(np.abs(data[[0,-1]])) < 128, name
            with wave.open(str(root / "Preview/HorizonJapanese.wav")) as original:
                assert original.getnframes() == frames and original.getframerate() == rate
                source = np.frombuffer(original.readframes(frames), dtype="<i2").reshape(-1,2)
            n = round(.18*rate)
            assert np.array_equal(data[:-n],source[:-n])
            assert np.array_equal(data[-n:],np.rint(source[-n:]*(.5+.5*np.cos(np.linspace(0,np.pi,n)))[:,None]))
            for start, stop in [(1.48,2.4),(3.36,5.8),(6.31,7.44),(8.4,8.85),(12.48,12.79)]:
                take = data[round(rate*start):round(rate*stop)]
                assert np.sqrt(np.mean(take**2)) > 1950, name
print(f"Verified {len(expected)} imported samples across {len(events)} events.")
