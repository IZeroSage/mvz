"""Use one continuous Japanese recording for the cast, render only the ash sound."""
from pathlib import Path
import wave
import numpy as np
import render_audio as a
from render_audio import SR, time, put, air, sine, arc, edge

def sequence():
    clip = Path(__file__).resolve().parents[2] / "Preview" / "HorizonJapanese.wav"
    with wave.open(str(clip)) as f:
        assert (f.getframerate(), f.getnchannels(), f.getsampwidth(), f.getnframes()) == (SR, 2, 2, 13*SR)
        pcm = np.frombuffer(f.readframes(f.getnframes()), dtype="<i2").reshape(-1, 2).copy()
    # The source cuts through the second impact. Only smooth that tail, at unity pitch.
    n = round(.18 * SR)
    gain = .5 + .5 * np.cos(np.linspace(0, np.pi, n))
    pcm[-n:] = np.rint(pcm[-n:] * gain[:, None])
    with wave.open(str(a.OUT / "SW_HorizonSequence_01.wav"), "wb") as out:
        out.setparams((2, 2, SR, 0, "NONE", ""))
        out.writeframes(pcm.tobytes())


def dissolve():
    t = time(1.11)
    x = .41*sine(t,54+172*np.exp(-12*t))*arc(t,.012,.14)
    x += .54*air(t,280,198)*arc(t,.029,.21)
    x += .21*air(t,1810,1310)*arc(t,.005,.135)
    for i in range(35):
        start = .69*a.rng.random()**2
        g = time(.14)
        note = a.rng.choice([293.66,440.,587.33,880.,1174.66])*a.rng.uniform(.92,1.07)
        put(x,start,.128*(1-start)*sine(g,note*(.75+.32*np.exp(-23*g)))*arc(g,.002,.034))
    return x*edge(t)


if __name__ == "__main__":
    a.OUT.mkdir(parents=True,exist_ok=True)
    a.rng = np.random.default_rng(20261216)
    sequence()
    a.export("SW_Dissolve_01",dissolve(),1.15,.39)
