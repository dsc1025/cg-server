package game

func (a *BattleActor) countDeath() {
	switch {
	case a.Player != nil:
		a.Player.State.DeadCount++
	case a.Pet != nil:
		a.Pet.Fields[34]++
	default:
		a.enemyDeaths++
	}
}

func (a *BattleActor) countDefeat() {
	switch {
	case a.Player != nil:
		a.Player.State.KillPetCount++
	case a.Pet != nil:
		a.Pet.Fields[36]++
	default:
		a.enemyDefeats++
	}
}

func (t battleTargets) grantKillCredit(a *BattleActor, amount int32, shared bool) {
	t.ExperienceTotal += amount
	side := &t.Roster[0]
	if !shared && a == &side[10].Actor {
		slot := int(side[10].Fields[0])
		if uint(slot) < 10 && side[slot].Actor.Number >= 0 {
			a = &side[slot].Actor
		} else {
			for i := 0; i < 10; i++ {
				if side[i].Actor.Player != nil {
					a = &side[i].Actor
					break
				}
			}
		}
	}
	for i := 0; i < 10; i++ {
		if a == &side[i].Actor || shared && a == side[i].Actor.Mount {
			side[i].Actor.ExperienceCredit += amount
			return
		}
	}
}

func (t battleTargets) accountDeath(d *BattleActor, positions []int, combined, severe bool) bool {
	if len(positions) == 0 {
		return false
	}
	target, _ := d.view(t.data.Enemies)
	if severe {
		d.ActionFlags |= 1
	}
	if t.AccountingMode != 1 && (!combined || t.Type == 2) {
		d.countDeath()
	}
	for i, pos := range positions {
		_, a := t.actorAt(pos)
		if a == nil {
			return false
		}
		source, _ := a.view(t.data.Enemies)
		t.killFame(a, d, combined)
		if combined && t.Type != 2 {
			d.countDeath()
		}
		if (t.AccountingMode != 1 || combined) && target.Kind == 2 && source.Kind != 2 && a != d && (!combined || t.Type != 2) {
			t.grantKillCredit(a, *d.experienceValue()/int32(len(positions)), combined)
			if i == 0 && !t.collectLoot(d.Spawn, combined) {
				return false
			}
		}
		if !t.creditDefeat(a, d, combined, severe) {
			return false
		}
	}
	return t.AccountingMode != 1 || t.specialDeaths(positions)
}

func (t battleTargets) creditDefeat(a, d *BattleActor, combined, severe bool) bool {
	target, _ := d.view(t.data.Enemies)
	if !combined && (!severe && t.Type == 2 || (severe || t.Type == 1) && (target.Kind == 1 || target.Kind == 3)) {
		return true
	}
	if !combined || t.Type != 2 {
		a.countDefeat()
	}
	if !combined && a.Player != nil && d.creditTag == 1 {
		a.ActionFlags |= 0x10000
	}
	if a.Pet == nil {
		return true
	}
	source, _ := a.view(t.data.Enemies)
	gain := int32(1)
	if source.Level < target.Level {
		gain = 10
	}
	if combined {
		gain *= 2
	}
	return t.adjustLoyalty(a, gain)
}

func (t battleTargets) specialDeaths(positions []int) bool {
	if positions[0] >= 50 {
		side := positions[0] - 50
		if uint(side) > 1 || uint32(t.Roster[side][10].Fields[0]) >= 10 {
			return false
		}
	} else if uint(positions[0]) >= 20 {
		return false
	}
	for side := range t.Roster {
		for slot := 0; slot < 10; slot++ {
			e := &t.Roster[side][slot]
			a := &e.Actor
			if a.Number < 0 {
				continue
			}
			v, flags := a.view(t.data.Enemies)
			if v.HP > 0 || flags&1 != 0 {
				continue
			}
			if !t.specialCredit(e, a, positions) {
				return false
			}
			a.countDeath()
			switch {
			case a.Player != nil:
				s := &a.Player.State
				s.DataFlags1 |= 1
				if a.ActionFlags&1 != 0 && t.SideKind[side] == 0 {
					total := max(0, s.DuelPoint+a.ExperienceCredit)
					s.DuelPoint = min(100000000, total)
					if notify := t.notices.DuelUpdated; notify != nil && (t.Round != 1 || a.ExperienceCredit != 0) {
						notify(a.Number, a.ExperienceCredit, total)
					}
				}
			case a.Pet != nil:
				a.Pet.Flags |= 1
			default:
				a.Flags |= 1
			}
		}
	}
	return true
}

func (t battleTargets) specialCredit(e *BattleEntry, d *BattleActor, positions []int) bool {
	var stored int32
	switch {
	case d.Player != nil:
		t.SkillFlags |= 2
		stored = d.Player.State.DuelPoint
	case d.Pet != nil:
		return true
	case d.Spawn != nil && d.Spawn.BattleEnemy != nil:
		stored = d.Spawn.Accounting
	}
	amount := stored / 10
	d.ExperienceCredit -= amount
	side := positions[0] / 10
	if positions[0] >= 50 {
		side = positions[0] - 50
	}
	var recipients []*BattleActor
	if side == int(e.Fields[1]) {
		for i := 0; i < 10; i++ {
			other := &t.Roster[side^1][i].Actor
			if other.Number < 0 || other.Pet != nil {
				continue
			}
			if _, flags := other.view(t.data.Enemies); flags&1 == 0 {
				recipients = append(recipients, other)
			}
		}
	} else {
		for _, pos := range positions {
			_, a := t.actorAt(pos)
			if a == nil {
				return false
			}
			if a.Enemy.Kind == 2 {
				break
			}
			if a.Pet != nil {
				owner := t.Entry(a.Owner)
				if owner == nil {
					return false
				}
				a = &owner.Actor
			}
			recipients = append(recipients, a)
		}
	}
	for _, actor := range recipients {
		actor.ExperienceCredit += max(1, amount/int32(len(recipients)))
	}
	return true
}
