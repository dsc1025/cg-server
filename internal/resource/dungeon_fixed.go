package resource

import (
	"math"
	"slices"

	"github.com/dsc1025/cg-server/internal/random"
)

func (p FixedFloorPlan) Generate(id uint32, config, sequence int32, encounter uint16, b Borders, mt *random.MT) (*Map, bool) {
	boss := p.Width == 18 && p.Height == 22
	if id == 0 || id > math.MaxInt32 || !boss && (p.Width != 10 || p.Height != 10) {
		return nil, false
	}
	size := p.Width * p.Height
	m := &Map{ID: id, Name: p.Name, Width: p.Width, Height: p.Height, DungeonID: config, Sequence: sequence, EncounterLevel: p.Level, Tiles: make([]uint16, size), Objects: make([]uint16, size), Encounters: make([]uint16, size)}
	if m.EncounterLevel == 0 {
		m.EncounterLevel = 1
	}
	for i := range m.Tiles {
		m.Tiles[i], m.Encounters[i] = p.Ground, encounter
	}
	if boss {
		for y := 2; y <= 13; y++ {
			for x := 2; x <= 14; x++ {
				if y != 2 && y != 13 && x != 2 && x != 14 {
					continue
				}
				i := y*m.Width + x
				if p.Object == 0 {
					m.Tiles[i] = p.Wall
				} else {
					m.Objects[i] = p.Object
				}
			}
		}
		if !b.autotiles(m, mt, true) {
			return nil, false
		}
	}
	return m, true
}

type TemplateFloor struct {
	Map      *Map
	Areas    []Area
	Warps    [2]DungeonWarp
	Argument string
}

func (t DungeonTemplate) Generate(d *Data, id uint32, sequence, flag int32, outside Point) (TemplateFloor, bool) {
	var out TemplateFloor
	if d == nil || id == 0 || id > math.MaxInt32 || t.Floor < 0 || t.Floor > math.MaxInt32 || len(d.Encounters) > 65535 {
		return out, false
	}
	src := d.FindMap(Location{0, uint32(t.Floor)})
	if src == nil || src.Width < 1 || src.Height < 1 || src.Width > 65535 || src.Height > 65535 || t.X < 0 || t.Y < 0 || t.X >= src.Width-1 || t.Y >= src.Height-1 {
		return out, false
	}
	size := src.Width * src.Height
	if len(src.Tiles) != size || len(src.Objects) != size || src.Extension != nil && len(src.Collision) != size || src.Encounters != nil && len(src.Encounters) != size {
		return out, false
	}
	out.Argument = t.Argument(int(id), outside)
	if out.Argument == "" {
		return TemplateFloor{}, false
	}
	m := &Map{ID: id, Name: src.Name, Sequence: sequence, Width: src.Width, Height: src.Height, EncounterLevel: src.EncounterLevel, Tiles: slices.Clone(src.Tiles), Objects: slices.Clone(src.Objects), Encounters: slices.Clone(src.Encounters)}
	if src.Extension != nil {
		m.SourceFloor = int32(src.ID)
		m.Extension, m.Collision = slices.Clone(src.Extension), slices.Clone(src.Collision)
		m.BGM, m.Battle = src.BGM, src.Battle
	}
	if m.Encounters == nil {
		var ids []int
		for i, e := range d.Encounters {
			if e[2] == 0 && int(e[3]) == t.Floor {
				ids = append(ids, i)
			}
		}
		m.bind(d.Encounters, ids)
	}
	for _, a := range d.Areas {
		f := &a.Fields
		if f[4] == 0 && int(f[5]) == t.Floor {
			f[2], f[3], f[4], f[5] = 0, sequence, 1, int32(id)
			out.Areas = append(out.Areas, a)
		}
	}
	out.Map = m
	entry := Point{Location{1, id}, t.X, t.Y}
	outside.Group = 0
	out.Warps[0] = DungeonWarp{entry, outside, 0x19263, 0x19263, flag, 0, false}
	out.Warps[1] = DungeonWarp{Point{entry.Location, t.X + 1, t.Y + 1}, entry, 0x19263, 0x19263, 0, 0, false}
	return out, true
}
