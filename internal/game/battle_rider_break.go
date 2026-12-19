package game

import "fmt"

type ridingReflections struct {
	damage    int32
	positions []int
}

func (t battleTargets) riderBreak(pos int, rules BattleRules) bool {
	e, m := t.actorAt(pos)
	if m == nil || m.Pet == nil || m.riding == nil || e.Actor.Mount != m || e.Actor.Player == nil {
		return true
	}
	cmd := m.Commands[0]
	tech := inputTech(t.data.Skills, cmd.Tech)
	if tech == nil {
		return true
	}
	var targets []int
	low, high := int32(1), int32(6)
	target := int(cmd.Target)
	switch tech.Fields[2] {
	case 261:
		var ok bool
		targets, ok = t.magic(pos, target)
		if !ok {
			return false
		}
	case 263:
		low, high = 5, 8
		var status int
		targets, status = t.column(pos, target)
		if status == -1 {
			next, ok := t.retarget(pos, target)
			if !ok {
				return false
			}
			targets, status = t.column(pos, next)
		}
		if status < 0 {
			return status == -1
		}
	default:
		return true
	}
	first, ok := t.draw(low, high)
	if !ok {
		return false
	}
	second, ok := t.draw(low, high)
	if !ok {
		return false
	}
	if tech.Fields[2] == 263 {
		values := &m.Pet.Status.Values
		values[2] = max(0, values[5]-100)*4 + 20
		if m.modified {
			m.Values[2] = values[2]
		}
	}
	if len(targets) == 0 {
		return true
	}
	if !t.skillHeader(pos, m) {
		return false
	}
	hp := m.Pet.Fields[9]
	s := strikeContext{battleTargets: t, rules: rules, factor: float32(float64(first+second) * 0.05), secondary: e.secondaryFactor()}
	var refs ridingReflections
	for _, p := range targets {
		if !s.ridingHit(pos, p, &refs) {
			return false
		}
	}
	if _, ok = t.paySkill(pos); !ok {
		return false
	}
	return t.finishRiderBreak(pos, hp, refs)
}

func (s *strikeContext) ridingHit(pos, target int, refs *ridingReflections) bool {
	_, d := s.actorAt(target)
	if d == nil || d.State == 5 {
		return true
	}
	if _, dead := d.view(s.data.Enemies); dead&1 != 0 {
		return true
	}
	result, ok := s.strike(pos, target, 0, -1, false)
	if !ok {
		return false
	}
	if uint(result.cover) < 20 {
		s.HitCounts[result.cover]++
	}
	hit := physicalHit{victim: target, amount: result.damage}
	flags := uint32(1)
	aftermath := true
	if result.outcome == 3 {
		flags = 9
		if tech := inputTech(s.data.Skills, d.Commands[0].Tech); tech != nil && tech.Fields[2] == 9 {
			flags = 0x101
		}
	} else {
		hit, ok = s.physicalHit(pos, result.target, result.damage, 0, 0)
		if !ok {
			return false
		}
		switch hit.flags {
		case 0x10000000, 0x20000000:
			flags |= uint32(hit.flags)
			hit.amount = 0
			aftermath = false
		case -2, 0x2000:
			flags |= 0x2000
			aftermath = false
			if hit.flags == 0x2000 {
				refs.damage += hit.amount
				refs.positions = append(refs.positions, target)
				s.HitCounts[pos]++
			}
		default:
			if hit.flags != -1 {
				flags |= uint32(hit.flags)
			}
			if result.outcome == 1 {
				flags |= 2
				if !s.criticalInjury(pos, result, physicalHit{victim: target}, true, &flags) {
					return false
				}
			}
			aftermath = hit.flags != 0x4000 && hit.flags != 0x8000
		}
	}
	if aftermath {
		if f := &s.effectsEntry(target).Fields; f[66] > 0 {
			f[66] = 0
			flags |= 0x100000
		}
		hit.victim = target
		if !s.settleDeath(pos, hit, &flags) {
			return false
		}
		aftermath = d.Enemy.Kind != 2 || d.Enemy.HP > 0 || s.Type == 2
		if aftermath && (result.cover < 0 || d.Commands[0].Action != 2502) {
			wear, ok := s.restoreDurability(pos, target)
			if !ok {
				return false
			}
			flags += wear
		}
	}
	if !s.Output.Append(fmt.Sprintf("%X|f%X|d%X|", target, flags, uint32(hit.amount))) {
		return false
	}
	return !aftermath || s.equipmentAftermath(pos, target)
}

func (t battleTargets) finishRiderBreak(pos int, hp int32, refs ridingReflections) bool {
	_, m := t.actorAt(pos)
	p := m.Pet
	p.Fields[9] = hp
	flags := uint32(0x80000)
	severe := false
	if len(refs.positions) > 0 {
		ride := m.riding
		before := ride.current[0]
		p.Fields[9] = before
		m.riding = nil
		hit, ok := t.physicalHit(pos, pos, refs.damage, -1, 0)
		m.riding = ride
		if !ok {
			return false
		}
		severe = hit.severity != 0
		ride.current[0] = p.Fields[9]
		p.Fields[9] = hp - (before - ride.current[0])
		if before < 1 {
			applied, ok := t.injureActors([2]*BattleActor{m}, !severe, p.Fields[8])
			if !ok {
				return false
			}
			if severe {
				flags |= 0x40
			}
			if applied {
				flags |= 0x200000
			}
		}
	}
	if !t.separatePair(pos, flags) {
		return false
	}
	if p.Fields[9] <= 0 {
		e := t.Entry(m.Number)
		if e == nil {
			return false
		}
		pet := &e.Actor
		for _, source := range refs.positions {
			if _, a := t.actorAt(source); a != nil {
				t.killFame(a, pet, false)
			}
		}
		if t.AccountingMode == 1 && !t.specialDeaths([]int{t.positionOf(pet.Number)}) {
			return false
		}
		severity := 0
		if severe {
			severity = 1
		}
		if !t.physicalDeath(e, pet, severity) || !t.deathPenalty(e, pet, pet, severe) {
			return false
		}
	}
	return t.Output.Append("FF|")
}
