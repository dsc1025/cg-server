package game

import "github.com/dsc1025/cg-server/internal/resource"

type EncounterRequest struct {
	Kind, Selector                int
	IDs                           []int32
	ScaleToMap                    bool
	Location                      resource.Location
	Marker, ID, Level, LevelRange int32
}

func emptyWave() resource.EncounterFormation {
	var f resource.EncounterFormation
	for i := range f.Enemies {
		f.Enemies[i] = -1
	}
	for i := range f.Positions {
		f.Positions[i] = -1
	}
	return f
}

func (b *BattleRuntime) rollWave(d *resource.Data, index int, f *resource.EncounterFormation) bool {
	e := b.Entry(b.Initiator)
	if e == nil || e.Actor.Player == nil {
		return false
	}
	has := func(id int32) bool {
		for _, item := range e.Actor.Player.Items {
			if item != nil && item.Fields[0] == id {
				return true
			}
		}
		return false
	}
	wave, ok := d.RollEncounter(index, has, b.roll, f.Positions)
	if ok {
		*f = wave
	}
	return ok
}

func (b *BattleRuntime) FirstFormation(d *resource.Data, at resource.Point, req EncounterRequest) (resource.EncounterFormation, int) {
	f := emptyWave()
	if b.Type != 1 || d == nil || d.Enemies == nil || b.roll == nil || req.Kind < 0 || req.Kind > 4 || req.Kind == 1 && len(req.IDs) > 16 {
		return f, -1
	}
	valid := func(i int) bool { return i >= 0 && i < len(d.Encounters) && d.Encounters[i][10] != -1 }
	if req.Kind == 3 {
		f.Level = -1
	}
	record := -1
	switch req.Kind {
	case 1:
		if len(req.IDs) > 0 {
			n, ok := b.draw(0, int32(len(req.IDs)-1))
			if !ok {
				return f, -1
			}
			i := d.EncounterIndex(req.IDs[n])
			if valid(i) && !b.rollWave(d, i, &f) {
				return f, -1
			}
			if req.ScaleToMap || req.Location.Group == 1 {
				f.Level, f.LevelRange = -1, 1
				if m := d.FindMap(req.Location); m != nil {
					f.Level = damageInt(float64(m.EncounterLevel) * 1.2)
					f.LevelRange = max(1, damageInt(float64(f.Level)*0.1))
				}
			}
		}
		b.Markers[0] = req.Marker
	case 4:
		if req.Selector == 1 || req.Selector == 3 || req.Selector == 4 {
			i := d.EncounterIndex(req.ID)
			if req.Selector != 4 {
				var ok bool
				i, ok = d.SpecialEncounter(req.Selector, b.roll)
				if !ok {
					return f, -1
				}
			}
			if valid(i) && !b.rollWave(d, i, &f) {
				return f, -1
			}
			f.Level, f.LevelRange = req.Level, req.LevelRange
		}
	default:
		record, _ = d.EncounterAt(at.Location, at.X, at.Y)
		if valid(record) && !b.rollWave(d, record, &f) {
			return f, -1
		}
	}
	initialRange := f.LevelRange
	if req.Kind == 3 || req.Kind == 2 && f.Available {
		level := f.Level
		if req.Kind == 3 && valid(record) {
			level = damageInt(float64(level) * 1.2)
		}
		selector := 0
		if req.Kind == 3 {
			selector = 1
		}
		index, ok := d.SpecialEncounter(selector, b.roll)
		if !ok {
			return f, -1
		}
		if valid(index) {
			if !b.rollWave(d, index, &f) {
				return f, -1
			}
		} else {
			f = emptyWave()
		}
		f.Level = level
	}
	b.setNextWave(d, f.Next)
	b.EnemyLevel, b.EnemyLevelRange = f.Level, f.LevelRange
	if req.Kind != 1 {
		b.EnemyLevel = 0
	}
	f.LevelRange = initialRange
	category := 1
	if req.Kind >= 1 {
		category = 4
	}
	for _, i := range f.Enemies[:10] {
		if i >= 0 && i < len(d.Enemies.Enemies) && d.Enemies.Enemies[i].Fields[41] != 0 {
			category = 5
		}
	}
	return f, category
}

func (b *BattleRuntime) setNextWave(d *resource.Data, index int) {
	b.NextWave, b.nextWaveMap = index, nil
	if index >= 0 && index < len(d.Encounters) && d.Encounters[index][2] == 1 {
		b.nextWaveMap = d.FindMap(resource.Location{Group: 1, Floor: uint32(d.Encounters[index][3])})
	}
}

func (b *BattleRuntime) NextFormation(d *resource.Data) (resource.EncounterFormation, int) {
	f := emptyWave()
	index := b.NextWave
	if b.Type != 1 || index < 0 || d == nil {
		return f, -1
	}
	if index >= len(d.Encounters) || d.Encounters[index][10] == -1 || b.nextWaveMap != nil && d.FindMap(resource.Location{Group: 1, Floor: uint32(d.Encounters[index][3])}) != b.nextWaveMap {
		b.NextWave, b.nextWaveMap = 0, nil
		return f, 0
	}
	if !b.rollWave(d, index, &f) {
		return f, -1
	}
	b.setNextWave(d, f.Next)
	if !f.Available {
		return f, 0
	}
	f.Level, f.LevelRange = b.EnemyLevel, b.EnemyLevelRange
	if !f.DrawPositions(b.roll) {
		return f, -1
	}
	return f, 1
}
