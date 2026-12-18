package random

const period uint32 = 2147483646

type Stream struct{ state uint32 }

func (s *Stream) next() uint32 {
	if s.state == 0 {
		panic("unseeded stream")
	}
	s.state = uint32(uint64(s.state) * 48271 % 2147483647)
	return s.state
}
func (s *Stream) offset(span uint32) uint32 {
	if span < period-1 {
		bucket := (period - 1) / (span + 1)
		for {
			v := s.next() - 1
			if v < (span+1)*bucket {
				return v / bucket
			}
		}
	}
	if span == period-1 {
		return s.next() - 1
	}
	for {
		base := s.offset((span>>1)/1073741823) * period
		v := base - 1 + s.next()
		if v >= base && v <= span {
			return v
		}
	}
}
func (s *Stream) Between(a, b int32) int32 {
	if a > b {
		a, b = b, a
	}
	if a == b {
		return a
	}
	return a + int32(s.offset(uint32(b)-uint32(a)))
}

type Streams struct {
	Battle, Pet Stream
	Selection   MT
}

func Seed(epochNS, monotonicNS int64, pid int) uint32 {
	return uint32(epochNS) ^ uint32(uint64(epochNS)>>32) ^ uint32(monotonicNS) ^ uint32(pid)
}
func New(seed uint32) *Streams {
	s := &Streams{Battle: Stream{seed%period + 1}, Pet: Stream{(seed+1)%period + 1}}
	s.Selection.Seed(seed)
	return s
}

type Dungeon struct {
	Floor   Stream
	Shuffle MT
}

func (s *Streams) NewDungeon() *Dungeon {
	d := &Dungeon{Floor: Stream{s.Selection.Next()%period + 1}}
	d.Shuffle.Seed(s.Selection.Next())
	return d
}
