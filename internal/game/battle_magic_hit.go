package game

func (a damageActor) magicProtection() uint32 {
	switch {
	case a.typeState == 2:
		return 0x10000000
	case a.effects[63] > 0:
		return 0x10000
	case a.effects[62] > 0:
		return 0x20000
	case a.effects[64] > 0:
		return 0x40000
	}
	return 0
}

func (t battleTargets) dummyDoll(actor *BattleActor, damage, kind int32) (bool, bool) {
	if actor.Player == nil || damage < 0 || damage < actor.Player.State.HP {
		return false, true
	}
	for slot, item := range actor.Player.Items {
		if slot < 8 || item == nil || item.Fields[63] == 0 || item.Fields[45] != 15 || item.Fields[46] != kind {
			continue
		}
		change := t.notices.EquipmentChange
		return true, change != nil && change(actor.Number, -1, slot)
	}
	return false, true
}

func (t battleTargets) healHP(pos int, amount int32) {
	e, a := t.actorAt(pos)
	v, _ := a.view(t.data.Enemies)
	hp := min(v.MaxHP, v.HP+amount)
	switch {
	case a.Player != nil:
		a.Player.State.HP = hp
	case a.Pet != nil:
		a.Pet.Fields[9] = hp
		if e.Actor.Mount == a {
			e.Actor.splitRidingResource(0)
		}
	default:
		a.Enemy.HP = hp
	}
}

func (t battleTargets) magicHit(pos, target int, amount int32, missile, combined bool) (physicalHit, bool) {
	hit := physicalHit{amount: amount, victim: target}
	_, a := t.actorAt(pos)
	entry, d := t.actorAt(target)
	if a == nil || d == nil {
		return hit, false
	}
	if missile && amount < 0 {
		return hit, true
	}
	blocked, ok := t.barrier(pos, target)
	if !ok {
		return hit, false
	}
	if blocked {
		hit.flags = 0x20000000
		return hit, true
	}
	av, _ := a.view(t.data.Enemies)
	dv, ok := t.damageView(target, t.data.Enemies)
	if !ok {
		return hit, false
	}
	active := t.effectsEntry(target)
	param := &entry.Fields[7]
	effect := dv.magicProtection()
	drain := !missile && a.Commands[0].Action == 47
	if missile {
		if physical := dv.physics(); physical != 0 {
			effect = physical
		}
	} else {
		amount = max(1, amount)
		if effect == 0 {
			doll, valid := t.dummyDoll(d, amount, 2)
			if !valid {
				return hit, false
			}
			if doll {
				active.Fields[64]++
				if active.Fields[64] > 0 {
					effect = 0x40000
				}
			}
		}
	}
	guard := capable(&active.Fields)
	if guard && dv.action == 43 && (missile || effect == 0) {
		rate, valid := t.guardRate(d)
		if !valid {
			return hit, false
		}
		amount = reducedHit(amount, rate)
		if !drain {
			amount = max(1, amount)
		}
	}
	proposed := dv.HP
	hit.flags = int32(effect)
	switch effect {
	case 0x10000000:
		if missile {
			amount = 0
		}
	case 0x4000, 0x20000, 0x2000, 0x10000:
		if missile {
			amount = damageInt(float64(*param)*float64(amount)/100 + float64(amount))
		} else {
			change := float32(float32(float64(*param)*.01) * float32(amount))
			amount = speedInt(change + float32(amount))
		}
		active.consumeProtection()
		if effect == 0x4000 || effect == 0x20000 {
			proposed += amount
		} else {
			if combined && !missile {
				hit.amount = amount
				return hit, true
			}
			hit.victim = pos
			proposed = av.HP
			if !missile {
				if drain {
					amount = max(1, amount)
				}
				proposed -= amount
				if drain && proposed >= 0 {
					proposed += amount / 2
				}
			}
		}
	case 0x8000, 0x40000:
		if *param < 2 {
			active.consumeProtection()
		} else {
			(*param)--
		}
	default:
		if guard {
			switch dv.action {
			case 1:
				if missile {
					hit.flags = 4
				}
			case 43:
				hit.flags = 0x400
			case 44:
				hit.flags = 0x800
			}
		}
		proposed -= amount
		if drain {
			if a.Number != d.Number {
				t.healHP(pos, amount/2)
			} else if proposed >= 0 {
				proposed += amount / 2
			}
		}
	}
	hit.amount = amount
	t.finishHit(&hit, proposed)
	return hit, true
}
