package resource

import (
	"errors"
	"math"
	"slices"
	"strings"
	"time"
)

type DungeonConfig struct {
	Text   [3]string
	Fields [116]int32
}
type Schedule [4][]int32
type DungeonData struct {
	Configs []DungeonConfig
	Times   map[int32]Schedule
	Borders Borders
}

func imageID(n int32) int32 {
	if n > 200000 {
		return n - 200000
	}
	return n
}
func (d *Data) loadDungeons(raw string) error {
	rows(raw, func(f []string) {
		if len(f) < 119 {
			return
		}
		var v DungeonConfig
		for i := range v.Text {
			v.Text[i] = clip(f[i], 63)
		}
		columns(f[3:], v.Fields[:])
		for _, idx := range []int{19, 20, 22, 23, 24, 25, 26, 33, 34, 21} {
			id := imageID(v.Fields[idx])
			if _, ok := d.tiles[uint16(id)]; !ok || id < 0 || id >= 65535 {
				return
			}
		}
		d.Dungeon.Configs = append(d.Dungeon.Configs, v)
	})
	if len(d.Dungeon.Configs) == 0 {
		return errors.New("no valid dungeon configs")
	}
	return nil
}
func parseTimes(raw string) map[int32]Schedule {
	out := map[int32]Schedule{}
	rows(raw, func(f []string) {
		if len(f) < 5 {
			return
		}
		id := decimal(f[0])
		if _, ok := out[id]; ok {
			return
		}
		var s Schedule
		for i, n := range []int{12, 31, 24, 60} {
			if f[i+1] == "*" {
				s[i] = []int32{9999}
				continue
			}
			for j, v := range strings.Split(f[i+1], ",") {
				if j >= n {
					break
				}
				s[i] = append(s[i], decimal(v))
			}
		}
		out[id] = s
	})
	return out
}
func (s Schedule) Matches(t time.Time) bool {
	for i, n := range []int{int(t.Month()), t.Day(), t.Hour(), t.Minute()} {
		v := s[i]
		if i == 3 {
			v = v[:min(24, len(v))]
		}
		if len(v) == 0 || v[0] != 9999 && !slices.Contains(v, int32(n)) {
			return false
		}
	}
	return true
}
func (c *DungeonConfig) Due(t time.Time, times map[int32]Schedule, a *ActiveDungeons, queued []int32) bool {
	f := &c.Fields
	if f[1] != 0 || f[17] <= 0 || !times[f[2]].Matches(t) {
		return false
	}
	n := 0
	for k := range a.active {
		if k.Config == f[0] {
			n++
		}
	}
	for _, id := range queued {
		if id == f[0] {
			n++
		}
	}
	return n < int(f[17])
}

type DungeonPlan struct {
	exitOnly    bool
	Count       int
	Positions   [4]int
	Special     [9]int
	Decorations []DecorationGroup
}
type DecorationGroup struct {
	Key, Weight, Forced int32
	Slots               []int
}

func (c *DungeonConfig) Plan(t Tiles, maps Maps, check func(Location, int, int) bool, r Random) (DungeonPlan, bool) {
	return c.plan(t, maps, check, r, nil)
}

func (c *DungeonConfig) plan(t Tiles, maps Maps, check func(Location, int, int) bool, r Random, warps map[Point]Point) (DungeonPlan, bool) {
	var p DungeonPlan
	if r == nil || check == nil {
		return p, false
	}
	f := &c.Fields
	for i := range 10 {
		idx := 54 + i*4
		img := imageID(f[idx])
		if img <= 0 {
			continue
		}
		var key, w int32
		if img < 100000 {
			key, w = f[idx+3], f[idx+1]
		}
		j := slices.IndexFunc(p.Decorations, func(g DecorationGroup) bool { return key > 0 && key == g.Key })
		if j < 0 {
			j = len(p.Decorations)
			p.Decorations = append(p.Decorations, DecorationGroup{Key: key})
		}
		g := &p.Decorations[j]
		g.Weight = max(g.Weight, w)
		g.Slots = append(g.Slots, i)
	}
	for i := range p.Decorations {
		g := &p.Decorations[i]
		if g.Weight > 100 {
			g.Forced = g.Weight - 100
			g.Weight = 0
		}
	}
	p.Count = r(int(f[36]), int(f[37]))
	if p.Count <= 0 {
		return DungeonPlan{}, false
	}
	for i, j := range []int{5, 11} {
		if i == 1 && f[12] == 0 {
			break
		}
		loc := Location{int(f[j]), uint32(f[j+1])}
		m := maps[loc]
		if m == nil {
			return DungeonPlan{}, false
		}
		ok := false
		for range 100 {
			x, y := r(int(f[j+2]), int(f[j+4])), r(int(f[j+3]), int(f[j+5]))
			if x < 0 || y < 0 || x >= m.Width || y >= m.Height {
				continue
			}
			if !check(loc, x, y) {
				to, used := warps[Point{loc, x, y}]
				if i != 1 || f[94] != 0 || f[j+2] != f[j+4] || f[j+3] != f[j+5] || !used || to.Group == 1 {
					continue
				}
				p.exitOnly = true
			}
			p.Positions[i*2], p.Positions[i*2+1] = x, y
			ok = true
			break
		}
		if !ok {
			return DungeonPlan{}, false
		}
	}
	if _, ok := c.wallSize(t); !ok {
		return DungeonPlan{}, false
	}
	p.Special[0] = r(1, p.Count)
	for i := range 8 {
		p.Special[i+1] = -1
		if f[98+i*2] > 0 && r(1, 100) <= int(f[99+i*2]) {
			p.Special[i+1] = r(1, p.Count)
		}
	}
	return p, true
}
func (c *DungeonConfig) wallSize(t Tiles) (int32, bool) {
	var biggest int32
	for _, j := range []int{22, 24, 26} {
		id := imageID(c.Fields[j])
		v := t[uint16(id)]
		if id < 0 || id >= 65535 || v[0] != v[1] || v[0] > math.MaxInt32-4 {
			return 0, false
		}
		biggest = max(biggest, v[0])
	}
	return biggest, true
}

type FloorPlan struct {
	Width, Height int
	Room          [4]int32
	Border        int32
	Tiles         [8]uint16
	Variation     int32
}

func (c *DungeonConfig) Floor(t Tiles, r Random) (FloorPlan, bool) {
	var p FloorPlan
	size, ok := c.wallSize(t)
	if !ok || r == nil {
		return p, false
	}
	f := &c.Fields
	for i := range p.Tiles {
		id := imageID(f[19+i])
		if id < 0 || id >= 65535 {
			return FloorPlan{}, false
		}
		p.Tiles[i] = uint16(id)
	}
	minimum := int32(5)
	p.Border = size + 4
	if p.Tiles[7] == 0 {
		minimum = 8
		p.Border = max(8, p.Border)
	}
	for _, i := range []int{0, 2} {
		a, b := f[42+i], f[43+i]
		p.Room[i], p.Room[i+1] = max(minimum, min(a, b)), max(a, b)
	}
	p.Width, p.Height = r(int(f[38]), int(f[39])), r(int(f[40]), int(f[41]))
	p.Variation = f[53]
	return p, true
}
func (c *DungeonConfig) Encounter(index, count int) (int32, int32, bool) {
	if count <= 0 || index < 0 || index >= count {
		return 0, 0, false
	}
	v := int64(c.Fields[47])
	delta := int64(c.Fields[48]) - v
	if int64(int32(delta)) != delta {
		return 0, 0, false
	}
	step := float32(delta) / float32(count)
	if step >= 1<<31 {
		return 0, 0, false
	}
	if step != 0 {
		pos := float32(index) * step
		if pos >= 1<<31 || pos < -(1<<31) {
			return 0, 0, false
		}
		v += int64(math.Ceil(float64(pos))) - 1
	}
	if int64(int32(v)) != v {
		return 0, 0, false
	}
	if v == 0 {
		v = 1
	}
	return int32(v), int32(step), true
}
