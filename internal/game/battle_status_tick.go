package game

import "fmt"

func (a *BattleActor) attributeSum() int32 {
	var attributes [5]int32
	switch {
	case a.Player != nil:
		attributes = a.Player.Status.Attributes
	case a.Pet != nil:
		attributes = a.Pet.Status.Attributes
	case a.Spawn != nil && a.Spawn.BattleEnemy != nil:
		attributes = a.Spawn.Initial.Attributes
	}
	var sum int32
	for _, v := range attributes {
		sum += v
	}
	return sum
}

func (t battleTargets) statusDamage(a *BattleActor, amount int32) (float32, uint32, bool) {
	if a.TypeState == 2 {
		return 0, 0x10000000, true
	}
	value := float32(amount)
	if a.TypeState != 0 {
		rate, ok := t.treatment(damageActor{typeState: a.TypeState, treatment: a.Treatment}, t.data.Progression.Battle, 6)
		if !ok {
			return 0, 0, false
		}
		value = (float32(value*float32(rate)) + 50) / 100
	}
	return value, 0, true
}

func (t battleTargets) poisonTick(pos int, rate float32) bool {
	entry, a := t.actorAt(pos)
	draw, ok := t.draw(9, 11)
	if !ok {
		return false
	}
	rider := &entry.Actor
	riding := rider.Mount == a && a.riding != nil && rider.Player != nil
	amount := damageInt(float64(a.attributeSum()) * .01)
	if riding {
		amount = damageInt(float64(rider.attributeSum())*.01+float64(amount)) - 30
	}
	value := float32(amount-30) * rate * float32(float64(draw)*.1)
	amount = 2
	if speedInt(value) > 0 {
		amount = max(0, speedInt(value+value))
	}
	damage, flags, ok := t.statusDamage(a, amount)
	if !ok {
		return false
	}
	v, _ := a.view(t.data.Enemies)
	remaining := v.HP - speedInt(damage)
	if remaining < 1 {
		damage = float32(v.HP - 1)
	}
	hp := max(1, remaining)
	if riding {
		if remaining < 2 {
			damage--
			hp = 2
		}
		owner, pet := &rider.Player.State.HP, &a.riding.current[0]
		diff := *owner + *pet - hp
		part := diff / 2
		other := diff - part
		if part != other && *pet < *owner {
			part, other = other, part
		}
		*owner -= part
		*pet -= other
		if *owner < 1 {
			*owner, *pet = 1, hp-1
		}
		if *pet < 1 {
			*pet, *owner = 1, hp-1
		}
		a.Pet.Fields[9] = hp
	} else {
		t.directHeal(a, hp-v.HP)
	}
	return t.Output.Append(fmt.Sprintf("PSN|0|1|a%X|d%X|f%X|", pos, flags, uint32(speedInt(damage))))
}

func (t battleTargets) tickStatus(pos int, rules BattleRules) (bool, bool) {
	if !t.tickProtection(pos) {
		return false, false
	}
	entry, a := t.actorAt(pos)
	fields := &t.effectsEntry(pos).Fields
	for i := 65; i <= 70; i++ {
		if fields[i] < 1 {
			continue
		}
		switch i {
		case 65:
			if !t.poisonTick(pos, rules.PoisonRate) {
				return false, false
			}
		case 68:
			v, _ := a.view(t.data.Enemies)
			value := max(1, speedInt(float32(v.MaxFP)*rules.DrunkRate))
			damage, flags, ok := t.statusDamage(a, value)
			if !ok {
				return false, false
			}
			n := speedInt(damage)
			t.healFP(pos, -min(v.FP, n))
			if !t.Output.Append(fmt.Sprintf("PSN|2|1|a%X|f%X|d%X|", pos, flags, uint32(n))) {
				return false, false
			}
		case 70:
			entry.Fields[6]--
			if entry.Fields[6] > 0 {
				return true, true
			}
			fields[i] = 1
		}
		fields[i]--
		if fields[i] == 0 && !t.Output.Append(fmt.Sprintf("ANR|a%X|0|0|", pos)) {
			return false, false
		}
		return i != 66 && i != 67, true
	}
	return true, true
}
