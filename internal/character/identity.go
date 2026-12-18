package character

import "time"

type AccountID string

type Key struct {
	Account      AccountID
	Registration int32
}

type Identity string

// Generator uses elapsed monotonic time from the first sample, not wall clock deltas.
type Generator struct {
	origin   time.Time
	lastMS   int64
	sequence uint32
	random   twister
	started  bool
}

func NewGenerator(seed uint32) *Generator {
	g := new(Generator)
	g.random.seed(seed + 1)
	return g
}

// Next returns false when the caller must retry on a later tick.
func (g *Generator) Next(now time.Time) (Identity, bool) {
	const epoch = 0x18b323925eb
	if !g.started {
		g.origin = now
		g.started = true
	} else {
		ms := now.Sub(g.origin).Milliseconds()
		if ms < g.lastMS || (ms == g.lastMS && g.sequence == 0xfff) {
			return "", false
		}
		if ms == g.lastMS {
			g.sequence++
		} else {
			g.sequence = 0
		}
		g.lastMS = ms
	}
	value := ((g.origin.UnixMilli() + g.lastMS - epoch) << 22) | int64(g.sequence)
	return Identity(base62(value) + base62(int64(g.random.next()&0xffff))), true
}

func base62(n int64) string {
	const digits = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
	var buf [12]byte
	i := len(buf)
	v := uint64(n)
	if n < 0 {
		v = -v
	}
	for {
		i--
		buf[i] = digits[v%62]
		v /= 62
		if v == 0 {
			break
		}
	}
	if n < 0 {
		i--
		buf[i] = '-'
	}
	return string(buf[i:])
}
