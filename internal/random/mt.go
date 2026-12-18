package random

// Matches the MT19937 stream used by character_identity.c.
type MT struct {
	state [624]uint32
	index int
}

func (t *MT) Seed(seed uint32) {
	t.state[0] = seed
	for i := 1; i < len(t.state); i++ {
		prev := t.state[i-1]
		t.state[i] = 1812433253*(prev^(prev>>30)) + uint32(i)
	}
	t.index = len(t.state)
}

func (t *MT) Next() uint32 {
	s := &t.state
	if t.index == len(s) {
		for i := range s {
			bits := s[i]&0x80000000 | s[(i+1)%len(s)]&0x7fffffff
			s[i] = s[(i+397)%len(s)] ^ (bits >> 1)
			if bits&1 != 0 {
				s[i] ^= 0x9908b0df
			}
		}
		t.index = 0
	}
	v := s[t.index]
	t.index++
	v ^= v >> 11
	v ^= (v << 7) & 0x9d2c5680
	v ^= (v << 15) & 0xefc60000
	return v ^ (v >> 18)
}

func (t *MT) Between(a, b int32) int32 {
	if a > b {
		a, b = b, a
	}
	if a == b {
		return a
	}
	size := uint32(b) - uint32(a) + 1
	if size == 0 {
		return a + int32(t.Next())
	}
	threshold := -size % size
	for {
		product := uint64(t.Next()) * uint64(size)
		if uint32(product) >= threshold {
			return a + int32(product>>32)
		}
	}
}
func (t *MT) Shuffle(values []int, iterations int) bool {
	if len(values) == 0 || len(values) > 2147483647 || iterations < 0 {
		return false
	}
	for range iterations {
		a, b := t.Between(0, int32(len(values)-1)), t.Between(0, int32(len(values)-1))
		values[a], values[b] = values[b], values[a]
	}
	return true
}
