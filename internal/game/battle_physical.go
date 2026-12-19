package game

import (
	"fmt"

	"github.com/dsc1025/cg-server/internal/character"
)

func (a *BattleActor) battleItem(slot int) *character.Item {
	if slot < 0 {
		return nil
	}
	switch {
	case a.Player != nil && slot < len(a.Player.Items):
		return a.Player.Items[slot]
	case a.Pet != nil && slot < len(a.Pet.Equipment):
		return a.Pet.Equipment[slot]
	case a.Spawn != nil && slot < len(a.Spawn.Items):
		h := a.Spawn.Items[slot]
		if h.pool != nil {
			if item, ok := h.pool.Lookup(h); ok {
				return item.Item
			}
		}
	}
	return nil
}

func (b *BattleRuntime) weaponAttacks(a *BattleActor) (int, bool) {
	count := int32(1)
	for slot := 2; slot <= 3; slot++ {
		item := a.battleItem(slot)
		if item == nil || item.Fields[3] > 6 {
			continue
		}
		var ok bool
		count, ok = b.draw(item.Fields[14], item.Fields[15])
		if !ok {
			return 0, false
		}
	}
	return int(min(40, max(1, count))), true
}

func (s *strikeContext) normalTargets(pos, target int, a *BattleActor) ([]int, bool) {
	weapon := int(s.WeaponClass)
	if weapon == -1 {
		return []int{target}, true
	}
	if weapon == 5 || weapon == 6 {
		targets, status := s.weather(pos, target, weapon, 1)
		if status < 0 {
			return nil, status == -1
		}
		lo, hi := int32(1), int32(6)
		if weapon == 5 {
			lo, hi = 5, 8
		}
		n, ok := s.draw(lo, hi)
		s.factor = float32(float64(n) * 0.1)
		return targets, ok
	}
	count, ok := s.weaponAttacks(a)
	if !ok {
		return nil, false
	}
	s.factor = 1 / float32(count)
	return s.repeat(target, count, false)
}

func (t battleTargets) normalAttack(pos int, r BattleRules) bool {
	e, a := t.actorAt(pos)
	if a == nil {
		return false
	}
	if _, ok := t.modifiers(a, t.data); !ok {
		return false
	}
	target := int(a.Commands[0].Target)
	if !t.Reachable(pos, target, t.data.Enemies) {
		var ok bool
		target, ok = t.retarget(pos, target)
		if !ok {
			return false
		}
	}
	s := strikeContext{battleTargets: t, rules: r, factor: 1, secondary: e.secondaryFactor()}
	targets, ok := s.normalTargets(pos, target, a)
	if !ok {
		return false
	}
	if len(targets) == 0 {
		return true
	}
	for i, n := range targets {
		*t.Target(i) = int32(n)
	}
	*t.Target(len(targets)) = -1
	if !t.available(targets[0]) {
		alt, valid := t.retarget(pos, targets[0])
		if !valid || alt < 0 {
			return valid
		}
	}
	format := 0
	header := "SKL|s1C84|f0|i49|l1E|pFFFFFFFF|"
	if uint32(t.WeaponClass)-4 < 3 {
		format = 1
		header += fmt.Sprintf("w%X|a%X|", t.Animation, pos)
	} else {
		header += "a0|"
	}
	if !t.Output.Append(header) {
		return false
	}
	last, code, skip := -1, 0, false
	for i, n := range targets {
		if n == -1 || !t.available(pos) {
			break
		}
		_, defender := t.actorAt(n)
		if n == pos || !t.available(n) || defender.State == 5 {
			n, ok = t.retarget(pos, target)
			if !ok {
				return false
			}
			*t.Target(i) = int32(n)
			if n < 0 || n == pos {
				last = -1
				code = 0
				continue
			}
		}
		if i == 0 {
			t.checkTargetFame(a, n, false)
		}
		last = n
		code, ok = s.attackOnce(pos, n, format, false)
		if !ok {
			return false
		}
		if code == 2 {
			skip = true
		}
		if code == 3 {
			break
		}
	}
	if code == 2 && t.coverPosition != -1 {
		last, skip = t.coverPosition, false
	}
	if !skip && code != 3 {
		if _, ok := s.counters(last, pos); !ok {
			return false
		}
	}
	return t.Output.Append("FF|")
}

func (s *strikeContext) counters(pos, target int) (int, bool) {
	for i := 0; i < s.rules.MaxCounter && pos >= 0 && uint(target) < 20; i++ {
		yes, ok := s.counterTrigger(pos, target)
		if !ok || !yes {
			return target, ok
		}
		code, ok := s.attackOnce(pos, target, 2, true)
		if !ok || code != 0 {
			return target, ok
		}
		pos, target = target, pos
	}
	return target, true
}

func (s *strikeContext) attackOnce(pos, target, format int, counter bool) (int, bool) {
	var result strikeResult
	var ok bool
	mode := 0
	if counter {
		mode = 1
		result, ok = s.counterStrike(pos, target)
	} else {
		if uint(target) < 20 {
			s.HitCounts[target]++
		}
		result, ok = s.strike(pos, target, 0, -1, false)
		if e := s.AtPosition(pos); pos < 20 && e != nil && e.Actor.Mount == nil {
			result.damage = e.modifiedDamage(result.damage)
		}
		if uint(result.cover) < 20 {
			s.HitCounts[result.cover]++
		}
	}
	if !ok {
		return 0, false
	}
	var projectileStatus, applied int32
	if s.projectile != nil {
		projectileStatus, applied, ok = s.projectile.prepare(s, target, &result.damage)
		if !ok {
			return 0, false
		}
	}
	if !counter {
		_, original := s.actorAt(target)
		if original.Player != nil {
			view, _ := s.damageView(target, s.data.Enemies)
			if view.physics() == 0 {
				used, valid := s.dummyDoll(original, result.damage, 1)
				if !valid {
					return 0, false
				}
				if used {
					s.effectsEntry(target).Fields[61]++
				}
			}
		}
	}
	hit := physicalHit{victim: result.target, amount: result.damage}
	if counter || result.outcome != 3 {
		hit, ok = s.physicalHit(pos, result.target, result.damage, 0, mode)
		if !ok {
			return 0, false
		}
		if counter && result.outcome == 2 {
			return 1, true
		}
	}
	reflectsDamage := false
	if hit.flags == 0x2000 {
		hit.victim = pos
		_, a := s.actorAt(pos)
		v, _ := a.view(s.data.Enemies)
		cmd := a.Commands[0]
		reflectsDamage = !v.Ranged(cmd.Action, cmd.Tech) && cmd.Action != 4000 && cmd.Action != 18
		if !counter && uint(pos) < 20 && reflectsDamage {
			s.HitCounts[pos]++
		}
	}
	flags := s.attackFlags(pos, target, result, hit, counter, s.projectile != nil && s.projectile.ailment == 1)
	_, victim := s.actorAt(hit.victim)
	v, _ := victim.view(s.data.Enemies)
	if !s.settleStrike(pos, result, hit, counter, &flags) {
		return 0, false
	}
	_, actor := s.actorAt(pos)
	panicAttack := !counter && actor.Commands[0].Action == 25
	var extra int32
	if !counter && result.outcome != 3 && v.HP > 0 && hit.flags != 0x20000000 && hit.flags != 0x10000000 {
		switch actor.Commands[0].Action {
		case 32, 74, 4001:
			av, _ := actor.view(s.data.Enemies)
			if hit.flags != 0x2000 || !av.Ranged(actor.Commands[0].Action, actor.Commands[0].Tech) {
				if !s.strikeStatus(actor, hit.victim, &flags) {
					return 0, false
				}
			}
		case 25:
			extra, ok = s.panicHit(actor, hit.victim)
			if !ok {
				return 0, false
			}
			if extra != 0 {
				flags |= 0x80000
			}
		}
	}
	source := pos
	aftermath := counter || hit.amount > 0
	switch hit.flags {
	case 0x2000:
		aftermath = counter || hit.amount > 0 && reflectsDamage
		if !counter {
			source = result.target
		}
	case 0x4000, 0x8000, 0x10000000, 0x20000000:
		aftermath = false
	}
	aftermath = aftermath && result.outcome != 3
	if aftermath && hit.amount > 0 && (hit.flags == 0x2000 || result.cover < 0 || victim.Commands[0].Action != 2502) {
		wear, ok := s.restoreDurability(source, hit.victim)
		if !ok {
			return 0, false
		}
		if counter {
			flags |= wear
		} else {
			flags += wear
		}
	}
	if !s.writePhysical(pos, target, format, flags, hit.amount) {
		return 0, false
	}
	if p := s.projectile; p != nil && !s.Output.Append(fmt.Sprintf("%X|%X|%s|%X|", uint32(projectileStatus), applied, p.name, uint32(p.id))) {
		return 0, false
	}
	if aftermath && !s.equipmentAftermath(source, hit.victim) {
		return 0, false
	}
	if counter {
		if hit.severity != 0 {
			s.Roster[target/10][target%10].Fields[3] |= 1
		}
		if v.HP <= 0 {
			return 1, true
		}
		return 0, true
	}
	code := 0
	if result.cover >= 0 {
		if !s.Output.Append(fmt.Sprintf("%X|", result.cover)) {
			return 0, false
		}
		if flags&4 == 0 {
			code = 2
		}
	}
	if flags&0x800000 != 0 {
		code = 3
	}
	if panicAttack && !s.Output.Append(fmt.Sprintf("%X|", extra)) {
		return 0, false
	}
	return code, true
}
