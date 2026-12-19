package game

import "fmt"

func mountEffects(rider, pet *BattleEntry) {
	r, p := &rider.Fields, &pet.Fields
	primary := [4]int{65, 68, 69, 70}
	active := false
	for _, j := range primary {
		active = active || p[j] > 0
	}
	if !active {
		for _, j := range primary {
			if r[j] > 0 {
				for _, k := range primary {
					p[k] = 0
				}
				p[j] = r[j]
				break
			}
		}
	} else {
		merged := false
		for _, j := range primary[:3] {
			if p[j] > 0 && p[j] < r[j] {
				p[j] = r[j]
				merged = true
				break
			}
		}
		if !merged && p[70] > 0 {
			r[6] = max(r[6], p[6])
		}
	}
	if pet.Actor.ActionFlags&0x40000 == 0 {
		if rider.Actor.ActionFlags&0x40000 != 0 {
			pet.Actor.ActionFlags |= 0x40000
			copy(p[54:58], r[54:58])
		}
	} else {
		copy(r[46:48], p[46:48])
	}
	r[44] = max(r[44], p[44])
	p[72] = max(p[72], r[72])
	if p[71] > 0 || r[71] > 0 {
		var category int32
		if p[71] > 0 {
			category = p[5] / 10000
		}
		switch {
		case category < r[5]/10000:
			p[71] = r[71]
		case category > r[5]/10000:
			r[5] = p[5]
		default:
			p[71] = max(p[71], r[71])
		}
	}
	active = false
	for _, n := range p[59:65] {
		active = active || n > 0
	}
	if !active {
		copy(p[59:65], r[59:65])
		return
	}
	skip := p[60] < 1 && p[59] < 1 && p[63] < 1 && p[62] > 0 && p[62] < r[62]
	for _, j := range []int{60, 59, 63, 62, 61, 64} {
		if j == 61 && skip || p[j] < 1 {
			continue
		}
		if (j == 61 || j == 64) && (r[j] < 1 || r[7] < p[7]) {
			r[7] = p[7]
		}
		p[j] = max(p[j], r[j])
	}
}

func (t battleTargets) mountCommand(pos int, e *BattleEntry) bool {
	r := &e.Actor
	if r.Mount != nil {
		return t.Output.Append("RID|0|") && t.separatePair(pos, 0x80000)
	}
	m := t.selectedPet(e)
	if m == nil || m.Pet == nil || m.riding != nil {
		return true
	}
	cost, ok := t.skillCost(r)
	if !ok || r.Player.State.ForcePoint < cost {
		return ok
	}
	pet := t.Entry(m.Number)
	if pet == nil {
		return false
	}
	companion := (pos+5)%10 + pos/10*10
	p := m.Pet
	flags := uint32(0)
	if p.Flags&1 != 0 {
		flags |= 2
	}
	if pet.Fields[66] > 0 || pet.Fields[67] > 0 {
		flags |= 0x60
	}
	pt := inputTech(t.data.Skills, m.Commands[0].Tech)
	known := false
	for _, id := range p.Skills {
		if id >= 40330 && id <= 40332 {
			known = true
			break
		}
	}
	if flags != 0 || !known || pt == nil || uint(pt.Skill) >= uint(len(t.data.Skills.Skills)) || t.data.Skills.Skills[pt.Skill].Fields[0] != 260 {
		return t.Output.Append(fmt.Sprintf("RID|1|a%X|d%X|f%X|", pos, companion, flags))
	}
	tech := inputTech(t.data.Skills, r.Commands[0].Tech)
	var grade int32
	if tech != nil {
		grade = tech.Fields[3]
	}
	rate, ok := t.strikeOption(r, "CH:", 100)
	if !ok {
		return false
	}
	steps := max(20, p.Loyalty) * rate / 100
	hp, fp := p.Fields[9], p.Fields[10]
	mount := *m
	r.Mount = &mount
	if !t.BeginRiding(r, t.data, hp, fp) {
		r.Mount = nil
		return false
	}
	mount.riding.limit = [2]int32{mount.riding.unmounted.Values[0], mount.riding.unmounted.Values[1]}
	l := r.Player
	l.State.ForcePoint = max(0, l.State.ForcePoint-cost)
	p.Fields[9], p.Fields[10] = hp+l.State.HP, l.State.ForcePoint
	r.State = 9
	mountEffects(e, pet)
	mount.ActionFlags = m.ActionFlags
	pet.Fields[0] += 100
	pet.Fields[2] = 0
	pet.Actor = BattleActor{Number: -1, Owner: -1}
	if notify := t.notices.Mounted; notify != nil && !notify(r.Number, grade, steps) {
		return false
	}
	snapshot := *pet
	snapshot.Actor = mount
	snapshot.Fields[44] = e.Fields[44]
	flags = snapshot.separationFlags(p.Flags)&^8 | 4
	current, _ := e.Actor.view(t.data.Enemies)
	return t.Output.Append(fmt.Sprintf("RID|1|a%X|d%X|f80000|%s|%X|0|%X|%X|%X|%X|%X|%X|", pos, companion, l.State.Name, uint32(current.Image), uint32((p.Fields[8]+l.State.Level+1)/2), uint32(p.Fields[9]), uint32(p.Status.Values[0]), uint32(p.Fields[10]), uint32(p.Status.Values[1]), flags))
}
