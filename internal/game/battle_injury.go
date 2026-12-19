package game

import "strings"

func (t battleTargets) applyInjury(victim, source int, optional bool, level int32) (bool, bool) {
	e, d := t.actorAt(victim)
	_, a := t.actorAt(source)
	if d == nil || a == nil {
		return false, false
	}
	v, _ := d.view(t.data.Enemies)
	if v.Kind == 2 || t.Type == 2 {
		return false, true
	}
	if level == 0 {
		av, _ := a.view(t.data.Enemies)
		level = av.Level
	}
	targets := [2]*BattleActor{d}
	if e.Actor.Mount == d {
		targets[1] = &e.Actor
	}
	return t.injureActors(targets, optional, level)
}

func (t battleTargets) injureActors(targets [2]*BattleActor, optional bool, level int32) (bool, bool) {
	if t.Type == 2 {
		return false, true
	}
	applied := false
	for _, actor := range targets {
		if actor == nil {
			continue
		}
		if optional {
			draw, ok := t.draw(1, 100)
			if !ok {
				return false, false
			}
			if draw < 50 {
				continue
			}
		}
		view, _ := actor.view(t.data.Enemies)
		name := view.Name
		var attributes [5]int32
		switch {
		case actor.Player != nil:
			attributes = actor.Player.Status.Attributes
		case actor.Pet != nil:
			attributes = actor.Pet.Status.Attributes
			if actor.Pet.Text[1] != "" {
				name = actor.Pet.Text[1]
			}
		case actor.Spawn != nil && actor.Spawn.BattleEnemy != nil:
			attributes = actor.Spawn.Initial.Attributes
		}
		draw, ok := t.draw(10, 80)
		if !ok {
			return false, false
		}
		var total int32
		for _, n := range attributes {
			total += n
		}
		ratio := float32(attributes[0]) / float32(total)
		value := (1 - ratio) * float32(draw)
		amount := max(1, speedInt(value+float32(level-view.Level)))
		injury := actor.injuryValue()
		if *injury == 0 {
			actor.ActionFlags |= 0x2000
		}
		*injury = min(100, *injury+amount)
		actor.injuryDirty = true
		if !applied && !t.Deferred.Append("CHT|14|4|3|60|") {
			return false, false
		}
		if !t.Deferred.Append(strings.Replace(t.notices.Messages[664], "%s", name[:min(32, len(name))], 1)) {
			return false, false
		}
		applied = true
	}
	return applied, true
}

func (t battleTargets) criticalInjury(pos int, result strikeResult, hit physicalHit, counter bool, flags *uint32) bool {
	if result.outcome != 1 || hit.flags == 0x10000000 || hit.flags == 0x20000000 {
		return true
	}
	_, actor := t.actorAt(hit.victim)
	v, _ := actor.view(t.data.Enemies)
	if v.HP > v.MaxHP/4 {
		return true
	}
	source := pos
	if hit.victim == pos && !counter {
		source = result.target
	}
	applied, ok := t.applyInjury(hit.victim, source, false, 0)
	if applied {
		*flags |= 0x200000
	}
	return ok
}

func (t battleTargets) soulProtected(a *BattleActor) (bool, bool) {
	if a.ActionFlags&0x2000 != 0 {
		a.ActionFlags &^= 0x2000
		return true, true
	}
	injury := a.Player.State.Injury
	band := 0
	if injury != 0 {
		band = min(4, max(1, int((injury-1)/25)+1))
	}
	rates := [5]int32{0, 30, 55, 80, 100}
	if item := a.battleItem(1); item != nil && item.Enabled && item.Fields[3] == 12 {
		rates = [5]int32{0, 0, 30, 40, 50}
	}
	n, ok := t.draw(0, 99)
	return n >= rates[band], ok
}
