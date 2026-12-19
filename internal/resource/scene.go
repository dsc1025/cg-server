package resource

import "strings"

var olderScenes = [8][5]uint32{{22140, 22141, 22142, 22143, 22143},
	{22140, 22141, 22142, 22143, 22143},
	{22135, 22136, 22137, 22138, 22139},
	{22131, 22131, 22131, 22131, 22131},
	{22131, 22131, 22131, 22131, 22131},
	{22145, 22146, 22147, 22148, 22149},
	{22145, 22146, 22147, 22148, 22149},
	{22145, 22146, 22147, 22148, 22149}}
var newerScenes = [8][6]uint32{{22972, 22973, 22972, 22973, 22972, 22973},
	{22972, 22973, 22972, 22973, 22972, 22973},
	{22970, 22971, 22970, 22971, 22970, 22971},
	{22979, 22979, 22979, 22979, 22979, 22979},
	{22979, 22979, 22979, 22979, 22979, 22979},
	{22974, 22975, 22976, 22974, 22975, 22976},
	{22974, 22975, 22976, 22974, 22975, 22976},
	{22977, 22977, 22977, 22977, 22977, 22977}}

type Location struct {
	Group int
	Floor uint32
}
type Maps map[Location]*Map
type DuelPolicy struct {
	Option int
	Floors []int
}

func ParseDuelPolicy(option int, list string) (DuelPolicy, bool) {
	p := DuelPolicy{Option: option}
	if option == 0 || list == "" {
		return p, true
	}
	for _, field := range strings.Split(list, ",") {
		if field == "" || len(p.Floors) == 100 {
			return DuelPolicy{}, false
		}
		p.Floors = append(p.Floors, int(decimal(field)))
	}
	return p, true
}

func (d *Data) DuelScene(at Point, random Random) (uint32, bool) {
	return d.FindMap(at.Location).DuelScene(d.tiles, at.X, at.Y, random)
}

func (p DuelPolicy) Exempt(floor int) bool {
	if p.Option == 0 {
		p.Floors = []int{1401, 33221, 43131, 59545, 59553}
	}
	for _, v := range p.Floors {
		if v == floor {
			return p.Option >= 0
		}
	}
	return p.Option < 0
}
func (maps Maps) Background(loc Location, category, version int, p DuelPolicy, random func(int, int) int) (uint32, bool) {
	floor := int(int32(loc.Floor))
	special := p.Exempt(floor)
	if m := maps[loc]; m != nil && m.Extension != nil && category != 2 {
		if special {
			return 22978, true
		}
		return m.Battle, true
	}
	if random == nil {
		return 0, false
	}
	newer := version > 2
	limit := 4
	if newer {
		limit++
	}
	i := random(0, limit)
	if i < 0 || i > limit {
		return 0, false
	}
	row := -1
	switch category {
	case 1:
		row = 1
		if floor < 10000 || newer && (floor >= 33000 && floor < 33999 || floor >= 43000 && floor < 44999) {
			row = 2
		}
	case 2:
		if newer && special {
			return 22978, true
		}
		row = 3
	case 3, 4, 5, 6:
		row = category + 1
	}
	if loc.Group == 1 && (category == 1 || category == 4 || row < 0) {
		row = 0
	}
	if row < 0 {
		return 18019, true
	}
	if newer {
		return newerScenes[row][i], true
	}
	return olderScenes[row][i], true
}
func (maps Maps) Metadata(loc Location, x, y, runtime int32) ([12]int32, bool) {
	m := maps[loc]
	if m == nil {
		return [12]int32{}, false
	}
	fields := [12]int32{int32(loc.Group), int32(loc.Floor), int32(m.Width), int32(m.Height), x, y, 0, 0, 0, int32(m.BGM), m.SourceFloor, runtime}
	if loc.Group == 1 {
		fields[6], fields[7] = m.DungeonID, m.Sequence
	}
	if m.Extension != nil {
		fields[8] = 1
	}
	return fields, true
}
