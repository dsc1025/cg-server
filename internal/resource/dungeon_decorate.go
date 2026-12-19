package resource

import (
	"math"
	"slices"
)

func (d *dungeonPositions) clearRectangle(r DungeonRoom) bool {
	for y := r.Y; y < r.Y+r.Height; y++ {
		for x := r.X; x < r.X+r.Width; x++ {
			i := y*d.m.Width + x
			if slices.Contains(d.occupied, [2]int{x, y}) || d.tiles[d.m.Tiles[i]][2] != 1 || d.m.Objects[i] != 0 {
				return false
			}
		}
	}
	return true
}

func (d *dungeonPositions) surroundings(r DungeonRoom) bool {
	m := d.m
	x0, y0, x1, y1 := r.X-1, r.Y-1, r.X+r.Width, r.Y+r.Height
	if x0 < 0 || y0 < 0 || x1 >= m.Width || y1 >= m.Height {
		return false
	}
	for _, x := range []int{x0, x1} {
		for _, y := range []int{y0, y1} {
			i := y*m.Width + x
			if d.tiles[m.Tiles[i]][2] != 1 || m.Objects[i] != 0 {
				return false
			}
		}
	}
	var open [4]bool
	for k, base := range [4]int{y0*m.Width + r.X, y1*m.Width + r.X, r.Y*m.Width + x0, r.Y*m.Width + x1} {
		if d.tiles[m.Tiles[base]][2] != 1 {
			continue
		}
		step, n := 1, r.Width
		if k >= 2 {
			step, n = m.Width, r.Height
		}
		open[k] = m.Objects[base] == 0
		for j := 1; j < n; j++ {
			if (m.Objects[base+j*step] == 0) != open[k] {
				return false
			}
		}
	}
	return (open[0] || open[1]) && (open[2] || open[3])
}

func (d *dungeonPositions) chooseDecoration(groups []DecorationGroup) []int {
	for i, g := range groups {
		if g.Forced > 0 {
			groups[i].Forced--
			return g.Slots
		}
	}
	remaining := int64(d.roll(1, 100))
	for _, g := range groups {
		remaining -= int64(g.Weight)
		if remaining <= 0 {
			return g.Slots
		}
	}
	return nil
}

func (d *dungeonPositions) decorate(l *dungeonLayout, c *DungeonConfig, groups []DecorationGroup) bool {
	if len(groups) == 0 {
		return true
	}
	groups = slices.Clone(groups)
	var remaining [10]int
	for _, room := range l.rooms {
		slots := d.chooseDecoration(groups)
		if len(slots) == 0 {
			continue
		}
		area := int64(room.Width) * int64(room.Height)
		if area > math.MaxInt32 {
			return false
		}
		for _, s := range slots {
			if s < 0 || s >= 10 {
				return false
			}
			amount := int64(c.Fields[56+4*s])
			if imageID(c.Fields[54+4*s]) >= 100000 {
				amount = 0
			}
			count := amount - 100
			if amount <= 100 {
				product := area * amount
				if product > math.MaxInt32 || product < math.MinInt32 {
					return false
				}
				count = int64(float64(product) * 0.01)
			}
			if count > 1000 {
				count = 999
			}
			remaining[s] = int(count)
		}
		cursor := 0
		var placed []DungeonRoom
		for len(placed) < 1000 {
			slot := -1
			for i := range slots {
				next := (cursor + i + 1) % len(slots)
				if remaining[slots[next]] > 0 {
					slot = slots[next]
					cursor = next
					break
				}
			}
			if slot < 0 {
				break
			}
			remaining[slot]--
			image := imageID(c.Fields[54+slot*4])
			if image < 0 || image >= 65535 {
				return false
			}
			props := d.tiles[uint16(image)]
			w, h := int(props[0]), int(props[1])
			if w >= room.Width || h >= room.Height {
				remaining[slot] = 0
				continue
			}
			if w <= 0 || h <= 0 {
				return false
			}
			r := DungeonRoom{d.roll(room.X, room.X+room.Width-w), d.roll(room.Y, room.Y+room.Height-h), w, h}
			if !d.clearRectangle(r) || props[2] == 0 && !d.surroundings(r) {
				continue
			}
			anchor := (r.Y+h-1)*d.m.Width + r.X
			if image >= 1000 && !(image >= 10000 && image < 20000 || image >= 30000 && image < 40000) {
				d.m.Tiles[anchor] = uint16(image)
				continue
			}
			d.m.Objects[anchor] = uint16(image)
			for y := r.Y; y < r.Y+h; y++ {
				for x := r.X; x < r.X+w; x++ {
					d.m.Tiles[y*d.m.Width+x] = 65534
				}
			}
			placed = append(placed, r)
		}
		for _, r := range placed {
			for y := r.Y; y < r.Y+r.Height; y++ {
				for x := r.X; x < r.X+r.Width; x++ {
					i := y*d.m.Width + x
					if d.m.Tiles[i] == 65534 {
						d.m.Tiles[i] = l.Tiles[0]
					}
				}
			}
		}
	}
	return true
}
