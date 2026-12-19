package game

import "fmt"

func (t battleTargets) cleanupRiding(roundEnd bool) bool {
	for side, kind := range t.SideKind {
		if kind != 0 {
			continue
		}
		for slot := 0; slot < 10; slot++ {
			a := &t.Roster[side][slot].Actor
			l, m := a.Player, a.Mount
			if l == nil || m == nil || m.Pet == nil || m.riding == nil || l.Pets[int(l.State.DefaultPet)] == nil {
				continue
			}
			if roundEnd {
				if t.notices.RidingExpired == nil || !t.notices.RidingExpired(a.Number) {
					continue
				}
			} else if l.RidingLevel() > 0 && m.Pet.Fields[9] > 0 && m.riding.current[0] > 0 {
				continue
			}
			if !t.Output.Append("RID|0|") || !t.separatePair(t.positionOf(a.Number), 0x80000) {
				return false
			}
		}
	}
	return true
}

func (e *BattleEntry) clearDeathEffects() {
	e.Actor.ActionFlags &^= 4
	clear(e.Fields[44:46])
	clear(e.Fields[54:58])
	clear(e.Fields[59:73])
}

func (e *BattleEntry) separationFlags(data uint32) uint32 {
	snapshot := *e
	snapshot.Fields[72] = 0
	flags := snapshot.sceneFlags(&snapshot.Actor, data, 1) &^ 0x10000400
	if e.Fields[72] > 0 {
		flags |= 0x800
	}
	return flags
}

func (t battleTargets) separatePair(pos int, flags uint32) bool {
	slot := t.rosterSlot(pos)
	if uint(slot) >= 5 {
		return false
	}
	side := pos / 10
	rider, pet := &t.Roster[side][slot], &t.Roster[side][slot+5]
	r := &rider.Actor
	m := r.Mount
	if m == nil || m.riding == nil || m.Pet == nil || r.Player == nil || pet.Actor.Number >= 0 {
		return false
	}
	companion := (pos+5)%10 + side*10
	if t.AtPosition(companion) != nil {
		return false
	}
	p, l := m.Pet, r.Player
	l.State.HP = max(0, p.Fields[9]-m.riding.current[0])
	l.State.ForcePoint = max(0, p.Fields[10])
	p.Fields[9], p.Fields[10] = m.riding.current[0], m.riding.current[1]
	p.Status = m.riding.unmounted
	m.riding = nil
	r.Mount = nil
	pet.Actor = *m
	pet.Fields[0], pet.Fields[1] = int32(companion%10), int32(side)
	pet.Fields[4] = 0
	if companion%10 < 5 {
		pet.Fields[4] = 1
	}
	r.State, pet.Actor.State = 3, 3
	if dismount := t.notices.Dismount; dismount != nil && !dismount(r.Number) {
		return false
	}
	source, destination := &t.Roster[side][pos%10], &t.Roster[side][companion%10]
	copy(rider.Fields[65:71], pet.Fields[65:71])
	if rider.Fields[70] > 0 {
		destination.Fields[6] = source.Fields[6]
	}
	if m.ActionFlags&0x40000 == 0 {
		r.ActionFlags &^= 0x40000
		clear(source.Fields[46:48])
		clear(destination.Fields[46:48])
		clear(rider.Fields[54:58])
	} else {
		r.ActionFlags |= 0x40000
		copy(destination.Fields[46:48], source.Fields[46:48])
		copy(rider.Fields[54:58], pet.Fields[54:58])
	}
	destination.Fields[44] = source.Fields[44]
	copy(rider.Fields[71:73], pet.Fields[71:73])
	destination.Fields[5] = source.Fields[5]
	copy(rider.Fields[59:65], pet.Fields[59:65])
	destination.Fields[7] = source.Fields[7]
	if l.State.HP < 1 {
		l.State.DataFlags1 |= 1
		rider.clearDeathEffects()
	}
	p.Flags &^= 1
	if p.Fields[9] < 1 {
		p.Flags |= 1
		pet.clearDeathEffects()
	}
	name := p.Text[1]
	if name == "" {
		name = p.Text[0]
	}
	v, _ := r.view(t.data.Enemies)
	pv, _ := pet.Actor.view(t.data.Enemies)
	return t.Output.Append(fmt.Sprintf("a%X|d%X|f%X|%s|%X|0|%X|%X|%X|%X|%X|%X|%s|%X|%X|%X|%X|%X|%X|%X|",
		pos, companion, flags, v.Name, uint32(v.Image), uint32(v.Level), uint32(v.HP), uint32(v.MaxHP), uint32(v.FP), uint32(v.MaxFP), rider.separationFlags(l.State.DataFlags1),
		battleNameEscape.Replace(name), uint32(pv.Image), uint32(pv.Level), uint32(pv.HP), uint32(pv.MaxHP), uint32(pv.FP), uint32(pv.MaxFP), pet.separationFlags(p.Flags)))
}
