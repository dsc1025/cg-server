package resource

import (
	"context"
	"errors"

	"github.com/dsc1025/cg-server/internal/random"
)

var errDungeonLayout = errors.New("invalid dungeon layout")

type roomLinks struct {
	neighbors  []int
	directions [4]bool
}
type dungeonLayout struct {
	FloorPlan
	rooms []DungeonRoom
	links []roomLinks
	tiles []uint16
}

func (r DungeonRoom) axes(vertical bool) (along, size, cross, span int) {
	if vertical {
		return r.Y, r.Height, r.X, r.Width
	}
	return r.X, r.Width, r.Y, r.Height
}

func (l *dungeonLayout) trace(source, dir, start, width int, visited []bool) (int, DungeonRoom) {
	vertical := dir%2 == 0
	initial, size, _, _ := l.rooms[source].axes(vertical)
	limit := l.Width
	if vertical {
		limit = l.Height
	}
	step := -1
	if dir == 1 || dir == 2 {
		step = 1
		initial += size
	}
	initial += step
	for ray := initial; ray > 0 && ray < limit; ray += step {
		hit, blocked := false, false
		for i, room := range l.rooms {
			along, length, cross, span := room.axes(vertical)
			if ray < along || ray >= along+length {
				continue
			}
			end := cross + span
			overlap := min(end, start+width) - max(cross, start)
			if !hit && overlap > 0 {
				hit = true
				if ray != initial && overlap >= int(l.Border) && (visited == nil || !visited[i]) {
					origin, last := ray+1, initial+1
					if step > 0 {
						origin, last = initial-1, ray
					}
					if vertical {
						return i, DungeonRoom{start, origin, width, last - origin}
					}
					return i, DungeonRoom{origin, start, last - origin, width}
				}
			}
			if start-1 >= cross && start-1 < end || start+width >= cross && start+width < end {
				blocked = true
			}
		}
		if blocked {
			break
		}
	}
	return -1, DungeonRoom{}
}

func corridorChoices(mt *random.MT, start int, values []int) {
	for i := range values {
		values[i] = start + i
	}
	if len(values) > 0 {
		mt.Shuffle(values, len(values))
	}
}

func (l *dungeonLayout) find(mt *random.MT, source int, visited []bool) (int, int, DungeonRoom) {
	var widths [1024]int
	var positions [2048]int
	directions := []int{0, 1, 2, 3}
	mt.Shuffle(directions, 10)
	for _, dir := range directions {
		_, _, start, size := l.rooms[source].axes(dir%2 == 0)
		n := max(0, size-2)
		if n > len(widths) {
			break
		}
		corridorChoices(mt, int(l.Border), widths[:n])
		for _, width := range widths[:n] {
			if width > size {
				continue
			}
			choices := positions[:size-width+1]
			corridorChoices(mt, start, choices)
			for _, pos := range choices {
				if target, bounds := l.trace(source, dir, pos, width, visited); target >= 0 {
					return target, dir, bounds
				}
			}
		}
	}
	return -1, 0, DungeonRoom{}
}

func (l *dungeonLayout) connect(source, target, dir int, b DungeonRoom) bool {
	i := len(l.rooms)
	if source == target || i >= 1019 || b.X < 0 || b.Y < 0 || b.Width < 1 || b.Height < 1 || b.X+b.Width > l.Width || b.Y+b.Height > l.Height {
		return false
	}
	opposite := (dir + 2) % 4
	l.rooms = append(l.rooms, b)
	l.links = append(l.links, roomLinks{neighbors: []int{source, target}})
	l.links[source].directions[dir] = true
	l.links[target].directions[opposite] = true
	l.links[i].directions[dir], l.links[i].directions[opposite] = true, true
	for _, v := range []int{source, target} {
		l.links[v].neighbors = append(l.links[v].neighbors, i)
	}
	for y := b.Y; y < b.Y+b.Height; y++ {
		for x := b.X; x < b.X+b.Width; x++ {
			l.tiles[y*l.Width+x] = l.Tiles[0]
		}
	}
	return true
}

func (l *dungeonLayout) reachable() ([]bool, bool) {
	if len(l.links) == 0 {
		return nil, true
	}
	seen := make([]bool, len(l.links))
	seen[0] = true
	queue := []int{0}
	for i := 0; i < len(queue); i++ {
		for _, v := range l.links[queue[i]].neighbors {
			if !seen[v] {
				seen[v] = true
				queue = append(queue, v)
			}
		}
	}
	return seen, len(queue) == len(seen)
}

func (l *dungeonLayout) join(ctx context.Context, mt *random.MT) (bool, error) {
	l.links = make([]roomLinks, len(l.rooms))
	for i := 0; i < len(l.rooms); {
		if err := ctx.Err(); err != nil {
			return false, err
		}
		if len(l.links[i].neighbors) == 0 {
			target, dir, b := l.find(mt, i, nil)
			if target >= 0 {
				if !l.connect(i, target, dir, b) {
					return false, errDungeonLayout
				}
				i = 0
				continue
			}
		}
		i++
	}
	for {
		visited, ok := l.reachable()
		if ok {
			return true, nil
		}
		added := false
		for i, seen := range visited {
			if !seen {
				continue
			}
			if err := ctx.Err(); err != nil {
				return false, err
			}
			target, dir, b := l.find(mt, i, visited)
			if target < 0 {
				continue
			}
			if !l.connect(i, target, dir, b) {
				return false, errDungeonLayout
			}
			added = true
			break
		}
		if !added {
			return false, nil
		}
	}
}

func (p FloorPlan) layout(ctx context.Context, tiles []uint16, rng *random.Dungeon) (*dungeonLayout, error) {
	if rng == nil || p.Border < 1 {
		return nil, errDungeonLayout
	}
	l := &dungeonLayout{FloorPlan: p, tiles: tiles}
	roll := func(a, b int) int { return int(rng.Floor.Between(int32(a), int32(b))) }
	for {
		if err := ctx.Err(); err != nil {
			return nil, err
		}
		rooms, ok := p.PlaceRooms(tiles, roll)
		if !ok {
			return nil, errDungeonLayout
		}
		l.rooms = rooms
		connected, err := l.join(ctx, &rng.Shuffle)
		if err != nil {
			return nil, err
		}
		if connected {
			return l, nil
		}
	}
}
