package resource

import (
	"math"
	"slices"

	"github.com/dsc1025/cg-server/internal/random"
)

type dungeonPositions struct {
	m        *Map
	tiles    Tiles
	rng      *random.Dungeon
	occupied [][2]int
}

func (d *dungeonPositions) inside(x, y int) bool {
	return x >= 0 && y >= 0 && x < d.m.Width && y < d.m.Height
}
func (d *dungeonPositions) pass(i int) bool {
	return d.tiles[d.m.Tiles[i]][2] != 0 && d.tiles[d.m.Objects[i]][2] != 0
}

func (d *dungeonPositions) offset(x, y int) int {
	forward, needed := 0, 0
	for step := 1; step <= 4; step++ {
		a, b := x+step, y-step
		if a > d.m.Width || b < 2 {
			break
		}
		if a == d.m.Width {
			return -1
		}
		i := b*d.m.Width + a
		if d.tiles[d.m.Tiles[i]][2] == 0 || d.m.Objects[i] != 0 {
			break
		}
		forward = step
	}
	for step := 0; step < 4; step++ {
		a, b := x-step, y+step
		if a < 2 || b > d.m.Height {
			break
		}
		if b == d.m.Height {
			return -1
		}
		if d.m.Objects[b*d.m.Width+a] != 0 {
			needed = 4 - step
			break
		}
	}
	if forward < needed {
		return -1
	}
	return needed
}

func (d *dungeonPositions) candidate(x, y int, special bool) ([2]int, bool) {
	if !d.inside(x, y) {
		return [2]int{}, false
	}
	i := y*d.m.Width + x
	if special && d.m.Objects[i] != 0 || !special && !d.pass(i) {
		return [2]int{}, false
	}
	offset := d.offset(x, y)
	if offset < 0 {
		return [2]int{}, false
	}
	p := [2]int{x + offset, y - offset}
	return p, !slices.Contains(d.occupied, p)
}

func (d *dungeonPositions) roll(a, b int) int { return int(d.rng.Floor.Between(int32(a), int32(b))) }

func (d *dungeonPositions) probe(room DungeonRoom, mx, my int, special bool) ([2]int, bool) {
	left, right := room.X+mx, room.X+room.Width-mx-1
	top, bottom := room.Y+my, room.Y+room.Height-my-1
	attempts := 10
	if special {
		attempts = 100
		// The special-floor probe uses the X margin for the lower Y bound.
		bottom = room.Y + room.Height - mx - 1
	}
	for _, v := range []int{left, right, top, bottom} {
		if v < math.MinInt32 || v > math.MaxInt32 {
			return [2]int{}, false
		}
	}
	for range attempts {
		if p, ok := d.candidate(d.roll(left, right), d.roll(top, bottom), special); ok {
			return p, true
		}
	}
	if special {
		p := [2]int{room.X + room.Width/2, room.Y + room.Height/2}
		return p, d.inside(p[0], p[1]) && !slices.Contains(d.occupied, p)
	}
	var choices [30][2]int
	n := 0
	for dy := 0; dy < room.Height-my; dy++ {
		for dx := 0; dx < room.Width-mx; dx++ {
			choices[n] = [2]int{left + dx, top + dy}
			n++
			if n == 30 {
				n = d.roll(0, 29)
			}
		}
	}
	if n >= 3 {
		for range n {
			a, b := d.roll(0, n-1), d.roll(0, n-1)
			choices[a], choices[b] = choices[b], choices[a]
		}
	}
	for i := n - 1; i >= 0; i-- {
		if p, ok := d.candidate(choices[i][0], choices[i][1], false); ok {
			return p, true
		}
	}
	return [2]int{}, false
}

func (d *dungeonPositions) place(l *dungeonLayout, special bool) bool {
	indices, ok := l.StairRooms(l.rooms, d.rng.Shuffle.Shuffle)
	if !ok {
		return false
	}
	mx, my, count := 3, 3, 2
	if special {
		mx, my, count = 2, 2, 1
	}
	if l.Tiles[7] != 0 {
		mx, my = int(d.tiles[l.Tiles[5]][1])+1, int(d.tiles[l.Tiles[3]][0])+1
		if mx < 0 || my < 0 || mx > math.MaxInt32 || my > math.MaxInt32 {
			return false
		}
	}
	for k := range count {
		room := l.rooms[indices[k%len(indices)]]
		p, ok := d.probe(room, mx, my, special)
		if !ok {
			return false
		}
		i := p[1]*d.m.Width + p[0]
		if d.m.Objects[i] != 0 || d.tiles[d.m.Tiles[i]][2] == 0 {
			return false
		}
		d.occupied = append(d.occupied, p)
	}
	return special || d.connected(d.occupied[0], d.occupied[1])
}

func (d *dungeonPositions) connected(start, end [2]int) bool {
	if !d.inside(start[0], start[1]) || !d.inside(end[0], end[1]) {
		return false
	}
	type scan struct {
		point              [2]int
		axis, step, offset int
		scanned, second    bool
	}
	begin := func(p [2]int, axis int) scan { return scan{point: p, axis: axis, step: 1 - 2*axis} }
	seen := make([]bool, len(d.m.Tiles))
	for axis := range 2 {
		stack := []scan{begin(start, axis)}
		for len(stack) > 0 {
			s := &stack[len(stack)-1]
			if !s.scanned {
				for {
					p := s.point
					p[s.axis] += s.offset + s.step
					if !d.inside(p[0], p[1]) {
						break
					}
					i := p[1]*d.m.Width + p[0]
					if seen[i] || !d.pass(i) {
						break
					}
					if p == end {
						return true
					}
					seen[i] = true
					s.offset += s.step
				}
				s.scanned = true
			} else if s.offset != 0 {
				p := s.point
				p[s.axis] += s.offset
				s.offset -= s.step
				stack = append(stack, begin(p, 1-s.axis))
			} else if !s.second {
				s.step = -s.step
				s.scanned, s.second = false, true
			} else {
				stack = stack[:len(stack)-1]
			}
		}
	}
	return false
}
