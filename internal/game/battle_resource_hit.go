package game

import (
	"fmt"
	"strings"
)

func (t battleTargets) lossNotice(d *BattleActor, id, loss int32) bool {
	v, _ := d.view(t.data.Enemies)
	name := v.Name
	if d.Pet != nil {
		name = d.Pet.Text[0]
	}
	name = name[:min(32, len(name))]
	if id == 736 && t.notices.ExperienceLost != nil {
		t.notices.ExperienceLost(name, loss)
	}
	if loss <= 0 {
		id = 737
	}
	message := t.notices.Messages[id]
	if strings.Contains(message, "%d") {
		message = fmt.Sprintf(message, name, loss)
	} else {
		message = strings.Replace(message, "%s", name, 1)
	}
	return t.Deferred.Append("CHT|14|4|3|0|" + message)
}

func (t battleTargets) loseGold(d *BattleActor, damage int32) (bool, bool) {
	owner := t.equipmentOwner(d)
	if owner == nil {
		return false, false
	}
	gold := &owner.enemyGold
	if owner.Player != nil {
		gold = &owner.Player.State.Gold
	}
	if *gold < 1 {
		return false, true
	}
	var loss int32
	if d.TypeState != 2 {
		loss = min(*gold, damage)
		*gold = max(0, *gold-loss)
	}
	if owner.Player != nil && t.notices.ResourceUpdated != nil {
		t.notices.ResourceUpdated(owner.Number, 0x8000000, *gold)
	}
	return true, t.lossNotice(owner, 735, loss)
}

func (t battleTargets) resourceOutput(pos, target, format, cover int, flags uint32, amount int32, repeats int) (int, bool) {
	if !t.writePhysical(pos, target, format, flags, amount) {
		return 0, false
	}
	return t.resourceAftermath(pos, target, cover, flags, repeats)
}

func (t battleTargets) resourceAftermath(pos, target, cover int, flags uint32, repeats int) (int, bool) {
	victim := target
	if cover >= 0 {
		victim = cover
	}
	source := pos
	if flags&0x2000 != 0 {
		source, victim = victim, source
	}
	for i := 0; i < repeats; i++ {
		if !t.equipmentAftermath(source, victim) {
			return 0, false
		}
	}
	if cover >= 0 {
		if !t.Output.Append(fmt.Sprintf("%X|", cover)) {
			return 0, false
		}
		if flags&4 == 0 {
			return 2, true
		}
	}
	return 0, true
}

func (s *strikeContext) resourceStrike(pos, target int) (strikeResult, bool) {
	if uint(target) < 20 {
		s.HitCounts[target]++
	}
	result, ok := s.strike(pos, target, 0, -1, false)
	if !ok {
		return result, false
	}
	if e := s.AtPosition(pos); pos < 20 && e != nil && e.Actor.Mount == nil {
		result.damage = e.modifiedDamage(result.damage)
	}
	if uint(result.cover) < 20 {
		s.HitCounts[result.cover]++
	}
	return result, true
}

func (s *strikeContext) goldHit(pos, target, format int) (int, bool) {
	result, ok := s.resourceStrike(pos, target)
	if !ok {
		return 0, false
	}
	_, d := s.actorAt(result.target)
	v, _ := d.view(s.data.Enemies)
	amount := result.damage
	var flags uint32
	wake, repeats := true, 0
	if result.outcome == 3 {
		flags = s.physicalFlags(pos, result, physicalHit{victim: result.target}, false)
	} else {
		flags = 1
		if result.outcome == 1 {
			flags = 2
		}
		if result.cover >= 0 {
			flags |= 0x200
		}
		blocked, applied := false, false
		if v.Kind != 2 {
			blocked, ok = s.barrier(pos, result.target)
			if !ok {
				return 0, false
			}
			if !blocked {
				applied, ok = s.loseGold(d, amount)
				if !ok {
					return 0, false
				}
			}
		}
		if !blocked && !applied {
			amount = 0
		}
		switch {
		case blocked:
			flags |= 0x20000000
			wake = false
		case applied && d.TypeState == 2:
			flags |= 0x10000000
			wake = false
		default:
			repeats = 1
		}
	}
	f := &s.effectsEntry(result.target).Fields
	if d.Commands[0].Action == 1 && f[66] < 1 && f[67] < 1 {
		flags |= 4
	} else if wake && f[66] > 0 {
		f[66] = 0
		flags |= 0x100000
	}
	if result.outcome != 3 {
		wear, valid := s.restoreEquipment(pos, result.target)
		if !valid {
			return 0, false
		}
		flags += wear
	}
	return s.resourceOutput(pos, target, format, result.cover, flags, amount, repeats)
}

func (a *BattleActor) experienceValue() *int32 {
	switch {
	case a.Player != nil:
		return &a.Player.State.Exp
	case a.Pet != nil:
		return &a.Pet.Fields[41]
	case a.Spawn != nil && a.Spawn.BattleEnemy != nil:
		return &a.Spawn.Experience
	default:
		return &a.enemyExp
	}
}

func (s *strikeContext) experienceHit(pos, target, format int) (int, bool) {
	if uint(target) < 20 {
		s.HitCounts[target]++
	}
	cover, ok := s.cover(pos, target, -1)
	if !ok {
		return 0, false
	}
	victim := target
	var flags uint32
	if cover >= 0 {
		victim = cover
		flags = 0x200
		if cover < 20 {
			s.HitCounts[cover]++
		}
	}
	_, a := s.actorAt(pos)
	_, d := s.actorAt(victim)
	rate := int32(1)
	if tech := inputTech(s.data.Skills, a.Commands[0].Tech); tech != nil {
		if i := strings.Index(tech.Text[2], "AR"); i >= 0 {
			if i+3 < len(tech.Text[2]) {
				fmt.Sscanf(tech.Text[2][i+3:], "%d", &rate)
			}
			rate, ok = s.skillOption(a, s.data, tech, "AR", rate)
			if !ok {
				return 0, false
			}
		}
	}
	v, _ := d.view(s.data.Enemies)
	base, ok := s.data.Progression.Experience(false, int(v.Level), s.rules.MaximumLevel)
	if !ok {
		return 0, false
	}
	exp := d.experienceValue()
	var loss int32
	if d.TypeState == 2 {
		flags |= 0x10000000
	} else {
		loss = min(1000, speedInt(float32(float64(float32(rate))*0.01)*float32(*exp)))
	}
	*exp = max(0, *exp-loss)
	if d.TypeState != 2 || base >= 0 {
		flags |= 1
	}
	if !s.lossNotice(d, 736, loss) {
		return 0, false
	}
	if d.Player != nil && loss > 0 && s.notices.ResourceUpdated != nil {
		s.notices.ResourceUpdated(d.Number, 0x2000, *exp)
	}
	e := s.effectsEntry(victim)
	if e.Fields[66] > 0 && d.TypeState != 2 {
		e.Fields[66] = 0
		flags |= 0x100000
	}
	repeats := 0
	if loss > 0 {
		wear, valid := s.restoreDurability(pos, victim)
		if !valid {
			return 0, false
		}
		flags += wear
		repeats = 2
	}
	return s.resourceOutput(pos, target, format, cover, flags, loss, repeats)
}
