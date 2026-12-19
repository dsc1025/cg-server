package resource

import (
	"fmt"
	"math"
	"slices"
)

type DungeonFloor struct {
	FloorPlan
	Name                                string
	EncounterBase, EncounterStep, Level int32
	Special                             [9]bool
	Decorations                         []DecorationGroup
}

func (c *DungeonConfig) floorName(base string, number, limit int) string {
	if c.Fields[35] != 0 {
		base += fmt.Sprintf("%s%d%s", c.Text[1], number, c.Text[2])
	}
	name := fmt.Sprintf("%s|%d", base, c.Fields[115])
	return name[:min(len(name), limit-1)]
}

// OrdinaryFloor consumes the remaining forced decoration counts in generation order.
func (p *DungeonPlan) OrdinaryFloor(c *DungeonConfig, t Tiles, base string, index int, r Random) (DungeonFloor, bool) {
	var out DungeonFloor
	if c == nil || r == nil || len(base) >= 64 || p.Count > math.MaxInt32 || len(p.Decorations) > 10 {
		return out, false
	}
	start, step, ok := c.Encounter(index, p.Count)
	if !ok {
		return out, false
	}
	out.Name = c.floorName(base, index+1, 32)
	out.EncounterBase, out.EncounterStep = start, step
	level := float32(start) + float32(int64(c.Fields[48])-int64(c.Fields[47]))/float32(p.Count)
	if level >= 1<<31 || level < -1<<31 {
		out.Level = math.MinInt32
	} else {
		out.Level = int32(level)
	}
	out.Decorations = slices.Clone(p.Decorations)
	for i, g := range out.Decorations {
		if index == p.Count-1 {
			p.Decorations[i].Forced = 0
			continue
		}
		remaining := g.Forced
		if remaining > 0 && int32(r(1, 100)) < remaining*100/int32(p.Count) {
			remaining--
			for {
				roll := int32(r(1, 100))
				if remaining*100/int32(p.Count) <= roll {
					break
				}
				remaining--
				if remaining <= 0 {
					break
				}
			}
		}
		out.Decorations[i].Forced = g.Forced - remaining
		p.Decorations[i].Forced = remaining
	}
	out.FloorPlan, ok = c.Floor(t, r)
	if !ok || out.Width < 1 || out.Width > 65535 || out.Height < 1 || out.Height > 65535 {
		return DungeonFloor{}, false
	}
	for i, n := range p.Special {
		out.Special[i] = n == index+1
	}
	return out, true
}

type DungeonTemplate struct{ Family, Floor, X, Y int }

func (t DungeonTemplate) Argument(floor int, outside Point) string {
	if t.Family < 0 || t.Family > 2 || floor < 1 {
		return ""
	}
	return fmt.Sprintf("1,%d,%d,%d|1,%d,1,1|0,%d,%d,%d|%d|", floor, t.X, t.Y, floor, int32(outside.Floor), outside.X, outside.Y, t.Family)
}

func (c *DungeonConfig) Template(r Random) (DungeonTemplate, bool) {
	if r == nil {
		return DungeonTemplate{}, false
	}
	family := 0
	switch c.Fields[95] {
	case 4:
		family = r(0, 2)
	case 6:
		family = 1
	case 7:
		family = 2
	}
	choices := [3][]DungeonTemplate{{{0, 15101, 53, 48}, {0, 15102, 103, 93}}, {{1, 15201, 97, 37}}, {{2, 15301, 30, 53}}}
	if family < 0 || family >= len(choices) {
		return DungeonTemplate{}, false
	}
	index := r(0, len(choices[family])-1)
	if index < 0 || index >= len(choices[family]) {
		return DungeonTemplate{}, false
	}
	return choices[family][index], true
}
