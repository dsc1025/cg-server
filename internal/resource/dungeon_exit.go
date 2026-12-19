package resource

import "math"

type DungeonWarp struct {
	From, To                      Point
	SourceImage, DestinationImage int32
	SourceFlag, DestinationFlag   int32
	BothWays                      bool
}

func (p DungeonPlan) outside(c *DungeonConfig, end int) Point {
	i := 5 + 6*end
	return Point{Location{int(c.Fields[i]), uint32(c.Fields[i+1])}, p.Positions[2*end], p.Positions[2*end+1]}
}

func (c *DungeonConfig) internalWarp(from, to Point) DungeonWarp {
	a, b := c.Fields[32], c.Fields[31]
	if c.Fields[18] != 0 {
		a, b = b, a
	}
	return DungeonWarp{From: from, To: to, SourceImage: a, DestinationImage: b, BothWays: true}
}

func (p DungeonPlan) OrdinaryWarps(c *DungeonConfig, index, floor int, stairs [4]int, previous Point) []DungeonWarp {
	if index < 0 || index >= p.Count || floor <= 0 || floor > math.MaxInt32 {
		return nil
	}
	f := &c.Fields
	loc := Location{1, uint32(floor)}
	entry := Point{loc, stairs[0], stairs[1]}
	link := c.internalWarp(entry, previous)
	if index == 0 {
		link = DungeonWarp{entry, p.outside(c, 0), imageID(f[28]), imageID(f[27]), f[114], f[52], true}
	}
	result := []DungeonWarp{link}
	if index == p.Count-1 && f[12] != 0 && f[94] == 0 {
		end := p.outside(c, 1)
		bothWays := !p.exitOnly && end != p.outside(c, 0)
		result = append(result, DungeonWarp{Point{loc, stairs[2], stairs[3]}, end, imageID(f[30]), imageID(f[29]), f[114], f[52], bothWays})
	}
	return result
}

type FixedFloorPlan struct {
	Name                 string
	Width, Height        int
	Ground, Wall, Object uint16
	Level                int32
	NPC                  int32
	Exit                 *DungeonWarp
}

func (p DungeonPlan) FixedFloor(c *DungeonConfig, base string, boss bool, floor int, previous Point) (FixedFloorPlan, bool) {
	var out FixedFloorPlan
	f := &c.Fields
	if p.Count <= 0 || p.Count >= math.MaxInt32 || len(base) >= 64 || floor < 1 || floor > math.MaxInt32 || f[94] == 0 || !boss && f[95] > 3 {
		return out, false
	}
	delta := int64(f[48]) - int64(f[47])
	if int64(int32(delta)) != delta {
		return out, false
	}
	level := int64(f[47])
	if delta != 0 {
		pos := float32(p.Count+1) * (float32(delta) / float32(p.Count))
		if pos >= 1<<31 || pos < -1<<31 {
			return out, false
		}
		level += int64(math.Ceil(float64(pos))) - 1
	}
	if int64(int32(level)) != level {
		return out, false
	}
	out.Level = int32(level)
	if !boss && out.Level == 0 {
		out.Level = 1
	}
	out.Name = c.floorName(base, p.Count+1, 64)
	loc := Location{1, uint32(floor)}
	ground, wall, object := imageID(f[19]), imageID(f[20]), imageID(f[26])
	if ground < 0 || ground >= 65535 || boss && (wall < 0 || wall >= 65535 || object < 0 || object >= 65535) {
		return FixedFloorPlan{}, false
	}
	out.Ground = uint16(ground)
	if boss {
		out.Width, out.Height, out.Wall, out.Object, out.NPC = 18, 22, uint16(wall), uint16(object), f[94]
		link := c.internalWarp(Point{loc, 10, 19}, previous)
		out.Exit = &link
	} else {
		out.Width, out.Height = 10, 10
		if f[95] == 1 || f[95] == 3 {
			out.NPC = 770011
		}
		if f[95] == 1 || f[95] == 2 {
			to := p.outside(c, 0)
			to.Group = 0
			if f[11] != 0 {
				to = Point{Location{0, uint32(f[11])}, int(f[13]), int(f[14])}
			}
			out.Exit = &DungeonWarp{Point{loc, 9, 5}, to, imageID(f[30]), imageID(f[29]), f[114], 0, false}
		}
	}
	return out, true
}
