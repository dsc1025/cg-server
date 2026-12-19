package resource

import "github.com/dsc1025/cg-server/internal/random"

type wallShift struct {
	countdown int
	shifted   bool
}

func (s *wallShift) move(r *random.Stream) bool {
	if s.countdown > 0 {
		s.countdown--
		return s.shifted
	}
	if r.Between(0, 1) == 1 {
		if s.shifted {
			s.countdown--
		} else {
			s.countdown = 1
		}
		s.shifted = true
		return true
	}
	if s.shifted {
		s.shifted = false
		s.countdown = 1
	} else {
		s.countdown--
	}
	return false
}

type dungeonWalls struct {
	layout  *dungeonLayout
	objects []uint16
	roll    *random.Stream
}

func (w dungeonWalls) set(i int, wall uint16) {
	if wall == 0 {
		w.layout.tiles[i] = 0
		return
	}
	w.layout.tiles[i] = w.layout.Tiles[0]
	w.objects[i] = wall
}

func (w dungeonWalls) edge(i, outside, tangent int, endpoint bool, wall uint16) bool {
	l := w.layout
	corner := l.Tiles[7]
	if endpoint {
		for row := -1; row <= 1; row++ {
			for col := -1; col <= 1; col++ {
				if (row != 0 || col != 0) && l.tiles[i+row*l.Width+col] == 0 {
					w.set(i, corner)
					return true
				}
			}
		}
		return false
	}
	if l.tiles[outside] == 0 {
		w.set(i, wall)
		return true
	}
	if l.tiles[outside-tangent] == 0 || l.tiles[outside+tangent] == 0 {
		if corner != 0 {
			w.set(i, corner)
		}
		return true
	}
	return false
}

func (w dungeonWalls) draw(b DungeonBoundary) (int, bool) {
	l := w.layout
	room, dir := b.Room, b.Direction
	if room.X < 1 || room.Y < 1 || room.Width < 1 || room.Height < 1 || room.X+room.Width >= l.Width || room.Y+room.Height >= l.Height {
		return 0, false
	}
	horizontal := dir == 1 || dir == 3
	low, depth, first, length := room.axes(horizontal)
	perpendicular, inward := low, 1
	if dir == 2 || dir == 3 {
		perpendicular = low + depth - 1
		inward = -1
	}
	start, inc := first, 1
	if dir > 2 {
		start = first + length - 1
		inc = -1
	}
	tangent, normal := 1, l.Width
	if !horizontal {
		tangent, normal = normal, tangent
	}
	pivot, target := 0, 0
	if b.Special {
		if room.Width < 5 || room.Height < 5 {
			return 0, false
		}
		high := low + depth - 3
		if dir == 1 {
			high++
		}
		pivot = int(w.roll.Between(int32(first+2), int32(first+length-3)))
		target = int(w.roll.Between(int32(low+2), int32(high)))
	}
	var shift wallShift
	previous := false
	for step := 0; step < length; step++ {
		along := start + step*inc
		i := along*tangent + perpendicular*normal
		if b.Special {
			distance := (pivot - along) * inc
			if distance <= 0 && (target-perpendicular)*inward > 0 {
				if w.roll.Between(0, 1) != 0 {
					for k := 0; k < length-step; k++ {
						l.tiles[i+k*inc*tangent] = 0
					}
					perpendicular += inward
					i += inward * normal
				}
			} else if distance > 2 && step > 2 && shift.move(w.roll) {
				l.tiles[i], w.objects[i] = 0, 0
				i += inward * normal
			}
			w.set(i, b.Wall)
			continue
		}
		outside := i - inward*normal
		open := l.tiles[outside] == 0
		exposed := w.edge(i, outside, tangent, step == 0 || step == length-1, b.Wall)
		if l.Variation != 0 && open && previous && step > 2 && step < length-3 && shift.move(w.roll) {
			l.tiles[i], w.objects[i] = 0, 0
			w.set(i+inward*normal, b.Wall)
		}
		previous = exposed
	}
	return perpendicular, true
}

func (l *dungeonLayout) walls(objects []uint16, rng *random.Dungeon) bool {
	if len(objects) != len(l.tiles) || len(l.links) != len(l.rooms) {
		return false
	}
	w := dungeonWalls{l, objects, &rng.Floor}
	for i, room := range l.rooms {
		if !l.Boundaries(room, l.links[i].directions, 0, rng.Shuffle.Shuffle, w.draw) {
			return false
		}
	}
	return true
}
