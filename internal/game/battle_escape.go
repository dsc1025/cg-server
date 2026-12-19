package game

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
)

func (b *BattleRuntime) escapeRate(e *BattleEntry, a *BattleActor, d *resource.Data) int32 {
	v, _ := a.view(d.Enemies)
	rate := e.Fields[2] * 30
	if v.Kind == 2 {
		if a.Spawn != nil {
			def := d.Enemies.Enemies[a.Spawn.Index]
			rate += d.Enemies.Bases[def.Base].Fields[11]
		}
		return max(1, rate)
	}
	var highest int32
	for i := 0; i < 10; i++ {
		opponent := &b.Roster[1-e.Fields[1]][i].Actor
		if opponent.Number < 0 || opponent.State == 6 {
			continue
		}
		if opponent.ActionFlags&0x40 != 0 {
			highest -= 200
			break
		}
		other, _ := opponent.view(d.Enemies)
		highest = max(highest, other.Level)
	}
	if highest == 0 {
		return 100
	}
	return max(1, rate+(v.Level-highest)/2+min(5, max(1, v.Luck))*3)
}

func (b *BattleRuntime) escapeSkill(a *BattleActor, d *resource.Data) (int, bool) {
	l := a.Player
	for _, skill := range l.Skills {
		if skill.ID != 1008 {
			continue
		}
		var grade, rate int32
		limit := d.Skills.Limit(1008, l.State.MainJob)
		for j := len(skill.Techs) - 1; j >= 0; j-- {
			t := inputTech(d.Skills, skill.Techs[j])
			if t == nil || t.Fields[2] != 1008 || t.Fields[3] > limit {
				continue
			}
			_, text, found := strings.Cut(t.Text[2], "SR:")
			if !found {
				continue
			}
			fmt.Sscanf(text, "%d", &rate)
			var ok bool
			rate, ok = b.skillOption(a, d, t, "SR:", rate)
			if !ok {
				return 0, false
			}
			grade = t.Fields[3]
			break
		}
		if l.State.OtherFlags&1 != 0 && b.notices.EscapeSkill != nil {
			if !b.Output.Append("CHT|14|4|3|0|" + b.notices.EscapeSkill(grade, rate)) {
				return 0, false
			}
		}
		n, ok := b.draw(0, 99)
		if !ok {
			return 0, false
		}
		if n < rate {
			return 2, true
		}
		break
	}
	return 0, true
}

func (b *BattleRuntime) escape(pos int, d *resource.Data) bool {
	e, a := b.actorAt(pos)
	if a == nil || !b.Output.Append(fmt.Sprintf("ESC|e%X|", pos)) {
		return false
	}
	e.Fields[2]++
	forced := b.SideFlags[1-pos/10]&1 != 0
	code := 1
	var rate int32
	if !forced && b.Type != 2 {
		rate = b.escapeRate(e, a, d)
		n, ok := b.draw(1, 99)
		if !ok {
			return false
		}
		if n >= rate {
			code = 0
		}
	}
	if a.Pet != nil && e.Actor.Mount != a {
		code = 0
	}
	used := false
	if l := a.Player; l != nil && !forced {
		for slot := 8; slot < min(len(l.Items), 28); slot++ {
			item := l.Items[slot]
			if item == nil || item.Fields[63] == 0 || item.Fields[45] != 16 {
				continue
			}
			if b.notices.EscapeItem == nil || !b.notices.EscapeItem(a.Number, slot) {
				return false
			}
			code, used = 1, true
			break
		}
		if !used && code == 0 {
			var ok bool
			code, ok = b.escapeSkill(a, d)
			if !ok {
				return false
			}
		}
	}
	if b.notices.EscapeResult != nil {
		v, _ := a.view(d.Enemies)
		name := v.Name
		if a.Pet != nil && a.Pet.Text[1] != "" {
			name = a.Pet.Text[1]
		}
		b.notices.EscapeResult(name, code != 0, rate)
	}
	if code != 0 {
		if a.Player != nil && !used {
			for i, skill := range a.Player.Skills {
				if skill.ID == 1008 {
					if !b.targets(d).gainSkill(e, i, false) {
						return false
					}
					break
				}
			}
		}
		if q := b.targets(d); q.jobCategory(a) == 1 && a.Player.State.DataFlags1&1 == 0 {
			q.changeFame(a, -10)
		}
		a.State, a.ActionFlags = 6, a.ActionFlags|0x200
		e.Actor.State, e.Actor.ActionFlags = 6, e.Actor.ActionFlags|0x200
		if pet := b.selectedPet(e); pet != nil {
			pet.State = 6
		}
	}
	return b.Output.Append(fmt.Sprintf("f%X|", code))
}

func (w *World) ClearEscapedEnemies(h Handle[BattleRuntime]) {
	b, ok := w.Battle(h)
	if !ok || b.executing {
		return
	}
	for side := range b.Roster {
		for i := 0; i < 10; i++ {
			e := &b.Roster[side][i]
			if e.Actor.State == 6 && e.Actor.Enemy.Kind == 2 {
				w.releaseSpawn(e.Actor.Spawn)
				e.reset()
			}
		}
	}
}
