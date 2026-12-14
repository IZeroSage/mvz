"""Render the MVZ score and Foley from scratch. Needs Python 3 and NumPy."""
from pathlib import Path
import wave
import zlib

import numpy as np


OUT = Path(__file__).resolve().parents[2] / "Saved" / "AudioSource"
SR = 24000
TAU = np.pi * 2
rng = np.random.default_rng(42)


def time(sec):
    return np.arange(round(sec * SR)) / SR


def rms(x):
    return np.sqrt(np.mean(x ** 2))


def unit(x):
    return x / max(rms(x), 1e-8)


def edge(t, attack=.005, release=.01):
    return np.minimum(t / attack, 1) * np.minimum((t[-1] - t) / release, 1)


def arc(t, attack, decay):
    return (1 - np.exp(-t / attack)) * np.exp(-t / decay)


def freq(midi):
    return 440 * 2 ** ((midi - 69) / 12)


def sine(t, hz):
    if np.ndim(hz) == 0:
        return np.sin(TAU * t * hz)
    return np.sin(TAU / SR * np.cumsum(hz))


def filt(signal, bands):
    """Sum arbitrary resonant bands, including the formants of our vocal model."""
    f = np.fft.rfftfreq(len(signal), 1 / SR)
    curve = sum(gain / (1 + ((f - center) / width)**2) for center, width, gain in bands)
    curve *= np.minimum(f / 50, 1)
    return np.fft.irfft(np.fft.rfft(signal) * curve, n=len(signal))


def air(t, center, width):
    return unit(filt(rng.normal(size=len(t)), [(center, width, 1)]))


def drift(t, rate):
    points = 2 + int(rate * t[-1])
    return np.interp(t, np.linspace(0, t[-1], points), rng.uniform(-1, 1, points))


def put(bus, timestamp, mono, pan=0, wrap=False):
    """Mix a one-shot into a mono or stereo bus, optionally crossing a loop point."""
    start = round(timestamp * SR)
    if wrap:
        start %= len(bus)
    if bus.ndim == 2:
        mono = mono[:, None] * np.sqrt([(1 - pan) / 2, (1 + pan) / 2])
    if start >= len(bus):
        return
    n = min(len(mono), len(bus)-start)
    bus[start:start+n] += mono[:n]
    if wrap and n < len(mono):
        bus[:len(mono)-n] += mono[n:]


def room(x, decay, wet, loop=False):
    """Diffuse stone reflections, with wraparound when rendering continuous beds."""
    t = time(decay)
    impulse = (air(t, 1450, 1530) + air(t, 500, 300)) * np.exp(-6 * t / decay)
    impulse[:round(.028 * SR)] = 0
    size = len(x) if loop else 1 << (len(x) + len(impulse) - 1).bit_length()
    bounce = np.fft.irfft(np.fft.rfft(x, size) * np.fft.rfft(impulse, size), size)[:len(x)]
    return x + wet * rms(x) * unit(bounce)


def export(name, data, decay=.5, wet=.16):
    x = data.copy()
    if x.ndim == 1:
        x = room(x, decay, wet)
        x *= edge(time(len(x)/SR), .0015, min(.07, len(x)/SR*.125))
    x -= x.mean(axis=0)
    # Keep the music and the sharpest transients under the same peak ceiling.
    x = np.tanh(x / max(np.abs(x).max() * .66, rms(x) * 4.2)) * .88
    with wave.open(str(OUT / (name + ".wav")), "wb") as w:
        w.setparams((1 if x.ndim == 1 else 2, 2, SR, 0, "NONE", ""))
        w.writeframes((x * 32767).round().astype("<i2").tobytes())


def bell(t, hz, sustain=1):
    partials = [(1, 1., 1.), (2.002, .41, .85), (2.405, .20, .66),
                (3.01, .24, .45), (4.15, .12, .40), (5.43, .12, .25), (6.81, .10, .12)]
    return sum(sine(t, hz * ratio) * gain * arc(t, .003, sustain * ring)
               for ratio, gain, ring in partials if hz * ratio < SR*.45) * edge(t)


def drum(t, hz, sustain):
    tone = sine(t, hz*(1 + 1.65*np.exp(-78*t))) + .35*sine(t, hz*1.54)
    body = .32*air(t, hz*2.8, hz*1.25) + tone
    return (body*arc(t, .002, sustain) + .23*air(t, 1800, 900)*arc(t, .001, .026)) * edge(t)


def step(heavy=False, zombie=False):
    t = time(.63)
    pitch = rng.uniform(.87, 1.10) * (.79 if heavy else 1)
    body = drum(t, 112*pitch, .063 if heavy else .038)
    shoe = .38 * air(t, 410*pitch, 285) + .14 * air(t, 3300, 1950)
    x = body + shoe*arc(t, .001, .043)
    put(x, rng.uniform(.046, .087), .52 * shoe * arc(t, .002, .047))
    for _ in range(13):
        grain = time(rng.uniform(.012, .036))
        put(x, rng.uniform(.013, .18), .095 * air(grain, rng.uniform(920, 5900), 1400) * edge(grain))
    if zombie:
        x += air(t, rng.uniform(520, 890), 335) * (.22+.12*drift(t, 62)) * arc(t, .085, .127)
    else:
        x += .085 * air(t, 1900, 1200) * arc(t, .031, .092)
    return x


def voice(event):
    """Irregular vocal folds, layered breath, open vowel, then throat closure."""
    human = event.startswith("Hero")
    duration, curve, breath = {
        "Roar":        (1.42, [65, 81, 135, 117, 108, 86, 54], .31),
        "Growl":       (1.19, [53, 60, 74, 62, 70, 49], .17),
        "Attack":       (.63, [68, 105, 117, 83, 49], .35),
        "ZombieHurt":   (.65, [126, 124, 81, 62, 48], .28),
        "HeroHurt":     (.54, [119, 162, 125, 92, 82], .17),
        "HeroDeath":   (1.86, [163, 149, 140, 123, 80, 84, 55], .20),
        "ZombieDeath": (1.43, [108, 116, 95, 70, 61, 43, 35], .27),
    }[event]
    t = time(duration*rng.uniform(.9, 1.06))
    u = t / t[-1]
    strength = np.interp(u, [0, .08, .27, .47, .83, 1], [.25, .75, 1, .87, .35, 0])
    if event.endswith("Hurt"):
        strength *= np.exp(-2*u)
    f = np.interp(u, np.linspace(0, 1, len(curve)), curve) * rng.uniform(.94, 1.07)
    f *= 1 + .042*drift(t, 23) + (.01 if human else .095)*drift(t, 87)
    phases = np.cumsum(f) / SR
    source = np.exp(-10*(phases % 1))
    if not human:
        source += .78*np.exp(-15*((.497*phases + .2*drift(t, 14)) % 1))
        source += .19*np.sin(TAU*phases*.492)
    source *= 1 + .22*drift(t, 73)
    turbulence = rng.normal(size=len(t))
    source += breath*turbulence*(.36+.56*u)
    factor = rng.uniform(.90, 1.04) * (1 if human else .78)
    closed = [(335, 98, 1), (870, 120, .82), (2150, 270, .25), (3320, 310, .13)]
    opened = [(716, 122, 1), (1210, 133, .78), (2510, 223, .41), (3350, 216, .15)]
    def vowel(bands):
        return unit(filt(source, [(c*factor, w, a) for c,w,a in bands]))
    amt = np.sin(u**.71*np.pi) * (.28 if event == "Growl" else 1)
    throat = (1-amt)*vowel(closed) + amt*vowel(opened)
    x = throat + .35*unit(filt(source, [(145, 95, 1)]))
    x *= (1+.20*drift(t, 21))*strength
    if not human:
        x *= 1+.43*sine(t, 24+5*drift(t, 11))
    x += (.075+.14*u)*air(t, 2110, 1100)*np.sin(np.pi*u)
    x = np.tanh(x * (1.0 if human else 1.65))*edge(t, .019, .096)
    if event == "Attack":
        x += .74*air(t, 550, 427)*np.exp(-((u-.56)/.15)**2)
    if event.endswith("Death"):
        put(x, duration*.60, .85*step(heavy=True))
    return np.pad(x, (0, round(SR*.19)))


def hit():
    t = time(.57)
    x = drum(t, rng.uniform(68, 92), .10)
    x += (.74*air(t, 480, 370) + .42*air(t, 2640, 1670)) * arc(t, .001, .056)
    for _ in range(9):
        tt = time(.062)
        put(x, rng.uniform(.015,.104), .20 * sine(tt, rng.uniform(240,1100)*np.exp(-25*tt)) * edge(tt))
    return x


def fire(stage):
    sec = {"Charge":.52, "Cast":.84, "Fly":.63, "Impact":1.63}[stage]
    t = time(sec)
    u = t/sec
    pitch = rng.uniform(.88, 1.09)
    flames = air(t, 190*pitch, 139)*.7 + air(t, 1020, 758)*.34 + air(t, 4120, 1800)*.10
    flames *= 1+.28*drift(t, 31)
    for pops in range(37):
        tt = time(rng.uniform(.014, .061))
        put(flames, rng.uniform(0, sec), .53*air(tt, rng.uniform(980,4600), 800)*arc(tt, .001, .008))
    if stage == "Charge":
        shape = np.sin(np.pi*u**2)
        return shape*(flames + .5*sine(t, pitch*(94 + 350*u**2)))
    if stage == "Cast":
        shape = arc(t, .029, .153)
        return flames*shape + .78*drum(t, 89*pitch, .107) + .32*sine(t, 760*np.exp(-10*t)+93)*shape
    if stage == "Fly":
        return np.sin(np.pi*u)**2 * (flames + .43*sine(t, (258 - 130*u)*pitch))
    x = (1.35*drum(t, 55*pitch, .21) + flames*arc(t,.004,.39) +
         air(t, 90*pitch, 65)*arc(t, .048, .32))
    put(x, .12, .61*drum(t, 43*pitch, .29))
    return x


def ice(stage):
    sec = {"Charge":.55, "Cast":1.29, "Impact":.94, "Thaw":1.04}[stage]
    t = time(sec)
    u = t / sec
    wind = air(t, 2450, 2250)*.26 + air(t, 635, 478)*.65 + air(t, 214, 138)*.54
    x = np.zeros_like(t)
    count = {"Charge":11, "Cast":34, "Impact":19, "Thaw":14}[stage]
    for i in range(count):
        pos = (i+rng.random())/count
        if stage == "Charge":
            midi = 69+[0, 5, 7, 12, 17, 19, 24, 29, 31, 36, 41][i]
            start = pos*.41
        else:
            midi = rng.choice([62, 69, 74, 81, 86, 88, 93, 98]) + rng.uniform(-.58,.58)
            start = .84*sec*pos**2
        ring = bell(time(.48), freq(midi), rng.uniform(.063,.19))
        put(x, start, ring*rng.uniform(.14,.46))
    if stage == "Charge":
        return x + wind*.73*np.sin(np.pi*u**1.6)
    if stage == "Cast":
        return x + wind*arc(t,.049,.35)*1.6 + drum(t, 102, .16)
    if stage == "Impact":
        return x + wind*arc(t,.002,.07) + .61*drum(t, 154, .08)
    return x + wind*.24*np.sin(np.pi*u)


def ui(key):
    t = time({"Wave":2.5,"Defeat":3.55,"Menu":.56,"Ready":.72,"Denied":.42}[key])
    notes, gap = {
        "Wave":([50,57,62,65], .13),
        "Defeat":([57,53,52,49,38], .34),
        "Menu":([74,81], .047),
        "Ready":([81,86], .092),
        "Denied":([46,45], .103)
    }[key]
    x = np.zeros_like(t)
    for i, midi in enumerate(notes):
        put(x, gap*i, bell(t, freq(midi), t[-1]*.20))
    if t[-1] > 2:
        x += drum(t, 66, .72)
        x += .34*air(t, 176, 128)*arc(t, .18, .64)
    return x


def render_sfx():
    global rng
    events = dict(HeroStep=6, ZombieStep=5, Roar=4, Growl=4, Attack=4, Hit=4,
                  HeroHurt=3, ZombieHurt=4, HeroDeath=2, ZombieDeath=3, FireCharge=3,
                  FireCast=3, FireFly=2, FireImpact=4, IceCharge=3, IceCast=3,
                  IceImpact=4, IceThaw=3, Jump=2, Land=3, Wave=1, Defeat=1,
                  Menu=1, Ready=1, Denied=1)
    for key, count in events.items():
        for i in range(count):
            name = f"SW_{key}_{i+1:02d}"
            rng = np.random.default_rng(zlib.crc32(name.encode()))
            decay, wet = .52, .16
            if key.endswith("Step") or key == "Land":
                x = step(key == "Land", key.startswith("Zombie"))
                wet = .085
            elif key == "Jump":
                x = step()
                t = time(len(x)/SR)
                x += air(t, 1298, 869)*arc(t,.063,.12)*.72
            elif key == "Hit":
                x = hit()
            elif key.startswith("Ice"):
                x = ice(key[3:])
                decay, wet = 1.3, .31
            elif key.startswith("Fire"):
                x = fire(key[4:])
                decay, wet = 1.18, .25
            elif key in ("Wave", "Defeat", "Menu", "Ready", "Denied"):
                x = ui(key)
                decay, wet = 1.83, .31
            else:
                x = voice(key)
                decay, wet = 1.43, .26
            export(name, x, decay, wet)


def strings(t, midi, choir=False):
    """Three drifting players for each voice. Soft bow noise, string modes, slow vibrato."""
    root = freq(midi)
    x = np.zeros_like(t)
    for detune in [-.0047, 0, .0032]:
        shape = drift(t, 3.7)
        phase = np.cumsum(root*(1+detune+.0029*sine(t, rng.uniform(4.2,5.6))+.0031*shape))/SR
        phase += rng.random()
        # Smooth fractional pulse, no discontinuity at a phase boundary.
        radius = .88 if choir else .81
        x += np.sin(TAU*phase) / (1 + radius**2 - 2*radius*np.cos(TAU*phase))
    x += (.25 if choir else .39)*rng.normal(size=len(t))
    if choir:
        x = filt(x, [(385, 86, .85), (788, 140, .64), (2250, 170, .24), (3350, 240, .08)])
    else:
        x = filt(x, [(root, root*.64, .83), (218, 112, .67), (486, 172, .29), (1260, 490, .12)])
    return unit(x)*edge(t, t[-1]*.30, t[-1]*.46)*(.86+.14*drift(t, 2.8))


def pluck(t, midi):
    fundamental = freq(midi)
    body = .11*air(t, 2120, 1530)*np.exp(-91*t)
    for n in range(1, 10):
        hz = fundamental * n * (1 + .00019*n*n)
        body += (np.sin(n*1.1) / n**.81 * sine(t, hz) * np.exp(-2.16*n**.68*t))
    return body*edge(t, .003, .13)


def spatialize(bus, amount, rt):
    for ch in range(2):
        bus[:, ch] = room(bus[:, ch], rt, amount, loop=True)
    return bus


def progression():
    # A 16-bar passacaglia in D minor. 80 BPM, 4/4, returning on A7(b9).
    return .75, [
        (38, 45, 53, 64), (34, 41, 50, 57), (31, 43, 53, 58), (33, 40, 52, 61),
        (38, 45, 53, 62), (36, 43, 52, 58), (34, 41, 50, 57), (33, 40, 49, 55),
        (31, 43, 50, 58), (38, 45, 53, 57), (34, 41, 50, 57), (36, 43, 52, 60),
        (38, 45, 53, 62), (34, 41, 53, 62), (31, 38, 53, 58), (33, 40, 49, 58),
    ]


def score():
    beat, chords = progression()
    # (bar, beat, pitch, strength) for the church bells above the string ostinato.
    melody = [
        (0,0,74,.86), (0,1.5,69,.62), (0,2.5,77,.61), (1,0,76,.73), (1,2,74,.5),
        (2,1.5,70,.57), (2,2,69,.43), (2,3,67,.62), (3,0,64,.55), (3,2,73,.51),
        (4,0,74,.77), (4,1.5,69,.47), (4,2.5,77,.59), (5,0,79,.62), (5,3,76,.42),
        (6,0,77,.65), (6,1.5,74,.44), (6,3,69,.61), (7,2.5,73,.55), (7,3.5,76,.46),
        (8,0,79,.73), (8,2,82,.48), (9,0,81,.66), (9,1,77,.39), (9,2.5,74,.48),
        (10,0,70,.63), (10,1.5,77,.60), (10,2.5,81,.55), (11,0,79,.64), (11,2,76,.58),
        (12,0,74,.77), (12,2.5,77,.47), (13,0,76,.66), (13,1.5,74,.53),
        (14,0,70,.63), (14,1.5,69,.42), (14,2,67,.51), (15,0,64,.49), (15,2,61,.64),
    ]
    bus = np.zeros((round(len(chords)*4*beat*SR), 2))
    choir = np.zeros_like(bus)
    for bar, (root, fifth, third, upper) in enumerate(chords):
        start = bar*4*beat
        intensity = [.49,.83,1,.75][bar//4]
        for midi, gain, pan in [(root,.24,0), (fifth,.104,.42), (third,.083,-.42)]:
            put(bus, start-.19, strings(time(3.63), midi)*gain, pan, True)
        for midi, pan in [(third+12,-.33), (upper,.43)]:
            put(choir, start-.18, strings(time(3.6), midi, True)*.103*intensity, pan, True)

        for idx, midi in enumerate([root, fifth, third, fifth, root+12, fifth, upper, fifth]):
            if bar in [0,1,15] and idx % 2:
                continue
            at = start + idx*beat*.5 + rng.uniform(-.014,.014)
            put(bus, at, pluck(time(1.43), midi+12)*rng.uniform(.24,.38)*intensity,
                -.34 if idx%2 else .25, True)

        for tick, pitch, gain in [(0,57,.76), (1.5,92,.42), (2.5,67,.36), (3.5,104,.28)]:
            if bar in [0,1,15] and tick>0:
                continue
            put(bus, start+beat*tick, drum(time(1.41),pitch,.35)*gain*intensity, 0, True)
        if bar in [3,7,11,15]:
            for j in range(5):
                put(bus, start+beat*(2.75+j*.25), drum(time(.76),116-j*13,.16)*.062*(j+1), -.31, True)
            t = time(1.72)
            put(bus, start+3-1.42, air(t, 2700, 2330)*arc(t,.023,.34)[::-1]*.041, .46, True)
        if 4 <= bar < 14:
            for j in range(8):
                t = time(.34)
                shot = air(t, 5800, 1620)*arc(t, .007, .057)*(.013 if j%2 else .032)
                put(bus, start+beat*(.5*j+.25), shot, .56 if j%2 else -.55, True)

    for bar, off, midi, gain in melody:
        start = beat*(4*bar + off)
        note = bell(time(3.58), freq(midi), 1.04)
        put(choir, start, note*gain*.33, -.27, True)
        put(choir, start+beat*.75, note*gain*.074, .57, True)
        put(bus, start, pluck(time(1.43), midi-12)*gain*.31, -.12, True)
    for bar in [0,4,8,12]:
        put(choir, bar*4*beat, bell(time(7.5), freq(50), 2.86)*.33, .22, True)
    return spatialize(bus,.19,1.66) + spatialize(choir,.69,3.23)


def procession():
    """Second stem. Spiccato strings, lower brass and three sizes of marching drums."""
    beat, chords = progression()
    bus = np.zeros((round(len(chords)*4*beat*SR), 2))
    for bar, (root, fifth, third, upper) in enumerate(chords):
        start = bar*4*beat
        pattern = [root, root+12, fifth, root, third, fifth, root, root+12]
        for i, midi in enumerate(pattern):
            amp = .27 if i in (0, 3, 6) else .16
            downbeat = start+beat*i*.5
            tone = strings(time(.39), midi, False)
            put(bus, downbeat-.059, amp*tone, .35 if i%2 else -.35, True)
            if i in [3, 6] and bar % 2:
                put(bus, downbeat+.15, amp*.61*tone, .47, True)
        if bar%4 == 2:
            for midi, side in [(third, -.28), (fifth, .28)]:
                t = time(2.84)
                brass = np.tanh(2.5*strings(t, midi))*edge(t, 1.31, .62)
                put(bus, start, .29*brass, side, True)
        for tick in [0, .75, 1.5, 2, 2.5, 3.5]:
            large = tick in [0,1.5,2.5]
            hz = rng.uniform(68,76) if large else rng.uniform(99,125)
            gain = .78 if large else .49
            t = time(1.0)
            hit = drum(t, hz, .27) + .24*air(t, 774, 349)*arc(t, .003, .088)
            put(bus, start + tick*beat, hit*gain, .11 if large else -.37, True)
        for tick in ([1, 3] if bar%4 != 3 else [1, 2.75, 3, 3.25, 3.5, 3.75]):
            t = time(.47)
            snare = .47*air(t, 1490, 1030)*arc(t, .002, .092)
            snare += .23*air(t, 4500, 2630)*arc(t,.015,.063)
            snare += drum(t,165,.103)*.48
            put(bus, start+tick*beat, snare*(.37 if tick%1 else .58), .29, True)
    return spatialize(bus,.35,1.86)


def night_wind():
    # A different loop period keeps the distant metallic tails out of phase with the score.
    t = time(19)
    mix = np.zeros((len(t), 2))
    def swell(factor, phase=0):
        return .5 + .5*np.cos(TAU*factor*t/19 + phase)
    for ch in range(2):
        breath = (.16 + .34*swell(3,ch) + .13*swell(5,ch*.5))
        mix[:,ch] = (.63*air(t, 202, 169) + .14*air(t, 1290, 840))*breath
        mix[:,ch] += air(t, 466, 36)*.21*swell(2,ch*.5)*swell(1,4.6)
        mix[:,ch] += air(t, 6120, 1020)*.021*swell(4,.3)
    for _ in range(17):
        start = rng.uniform(0,19)
        hz = rng.uniform(747,1100)
        pan = rng.uniform(-1,1)
        for j in range(rng.integers(1,4)):
            put(mix, start+.065*j, .13*bell(time(.65),hz*rng.uniform(.8,1.2),.128), pan, True)
    return spatialize(mix,.36,2.31)


if __name__ == "__main__":
    OUT.mkdir(exist_ok=True, parents=True)
    render_sfx()
    rng = np.random.default_rng(20261214)
    export("SW_Vigil_01", score())
    export("SW_NightWind_01", night_wind())
    export("SW_Procession_01", procession())
    print(f"Rendered {len(list(OUT.glob('SW_*.wav')))} wav files in {OUT}")
