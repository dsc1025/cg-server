package game

import (
	"fmt"
	"time"

	"github.com/dsc1025/cg-server/internal/resource"
)

func (step BattleAction) position() int {
	if step.Position == 50 || step.Position == 51 {
		return step.Position
	}
	return step.Side*10 + step.Position
}

func (b *BattleRuntime) collectGuardians(now time.Time, d *resource.Data, rules BattleRules) bool {
	if b.SkillFlags&16 == 0 {
		return true
	}
	g := b.guardians
	if g == nil || g.next == nil {
		return false
	}
	if b.Round == 2 {
		for side := range b.Roster {
			for i := 0; i < 5; i++ {
				a := &b.Roster[side][i].Actor
				if a.Player == nil || a.Mount != nil && a.Player.State.DataFlags1&1 != 0 {
					continue
				}
				if !b.enterGuild(side, i) {
					return false
				}
			}
		}
	}
	for side := range b.Roster {
		c, ok := g.selectGuardian(side)
		if !ok {
			continue
		}
		if len(b.Order) >= 42 || b.Roster[side][10].Actor.Number >= 0 {
			return false
		}
		index, lo, hi, found := g.source(c.beast, d)
		if !found {
			continue
		}
		def := &d.Enemies.Enemies[index]
		if def.Base < 0 || def.Base >= len(d.Enemies.Bases) {
			continue
		}
		slot, ok := g.world.npcs.Acquire(NPC{})
		if !ok {
			continue
		}
		level, valid := b.draw(lo, hi)
		if !valid {
			g.world.npcs.Release(slot)
			continue
		}
		factory := g.factory
		factory.Roll = b.roll
		factory.Data = d
		enemy := factory.NewBattleGuardian(index, level, now, func(low, high int) int { return low + g.draw(uint32(high-low+1)) })
		if enemy == nil {
			g.world.npcs.Release(slot)
			continue
		}
		spawn := &BattleSpawn{BattleEnemy: enemy, Slot: slot, Talk: def.Fields[45]}
		a := enemyActor(spawn, def, &d.Enemies.Bases[def.Base])
		a.Enemy.Kind, a.Enemy.Weapon, a.TwoActions = 70, -1, false
		if c.beast != nil {
			a.Enemy.Name = c.beast.Name
		}
		a.PreviousRule, a.State, a.Cost = -1, 3, -1
		a.SelectedSuit = [2]int{-1, -1}
		a.OriginalTech = [2]int32{-1, -1}
		a.Commands[1] = resource.Command{Action: -1, Tech: -1, Target: -1}
		entry := &b.Roster[side][10]
		entry.reset()
		entry.Actor = a
		entry.Fields[0] = int32(side*10 + c.slot)
		if b.Roster[side][c.slot].Actor.Player == nil {
			entry.Fields[0] += 5
		}
		g.active[side] = c.beast
		pos := 50 + side
		cmd := &entry.Actor.Commands[0]
		selected, _ := b.chooseEnemy(entry, pos, d, cmd)
		if selected < -1 {
			return false
		}
		if selected == -1 {
			*cmd = resource.Command{Target: -1, Tech: -1}
		}
		speed, ok := b.actionSpeed(&entry.Actor, entry, 0, b.Mode, d, rules)
		if !ok {
			return false
		}
		g.consume(side, c)
		b.Order = append(b.Order, BattleAction{Number: a.Number, Side: side, Position: pos, Speed: speed, SideFlags: b.SideFlags[side]})
	}
	return true
}

func (b *BattleRuntime) releaseGuardian(side int) {
	e := &b.Roster[side][10]
	if b.guardians == nil || e.Actor.Enemy.Kind != 70 {
		return
	}
	b.guardians.world.releaseSpawn(e.Actor.Spawn)
	b.guardians.active[side] = nil
	e.reset()
}

func (b *BattleRuntime) releaseGuardians() {
	for side := range b.Roster {
		b.releaseGuardian(side)
	}
}

func (b *BattleRuntime) guardianAppearance(pos int, e *BattleEntry, d *resource.Data) bool {
	if pos < 50 || pos > 51 || b.guardians == nil {
		return false
	}
	side := pos - 50
	if b.AtPosition(int(e.Fields[0])) == nil {
		for slot := 0; slot < 10; slot++ {
			owner := &b.Roster[side][slot]
			if owner.Actor.Player != nil {
				e.Fields[0] = int32(10*side) + owner.Fields[0]
				break
			}
		}
	}
	mode := 2
	var sound, background int32
	if beast := b.guardians.active[side]; beast != nil {
		def, ok := d.Guild.Base[beast.Fields[0]]
		if !ok {
			return false
		}
		if beast.Fields[1] != 6 {
			mode = 1
		}
		sound, background = def[10], def[9]
	}
	debug := true
	for i := 0; i < 20; i++ {
		if p := b.AtPosition(i); p != nil && p.Actor.Player != nil && p.Actor.Player.State.OtherFlags&1 == 0 {
			debug = false
			break
		}
	}
	if debug {
		cmd := e.Actor.Commands[0]
		id := int32(-1)
		if t := inputTech(d.Skills, cmd.Tech); t != nil {
			id = t.Fields[2]
		}
		msg := b.notices.Messages[0x5d9]
		if msg != "" {
			msg = fmt.Sprintf(msg, id, cmd.Target, cmd.Tech)
		}
		if len(msg) >= 1024 || !b.Output.Append("CHT|14|4|3|0|"+msg+"|") {
			return false
		}
	}
	flags := uint32(9)
	for i, v := range e.Actor.Elements {
		if v != 0 {
			flags |= 1 << (24 + i)
		}
	}
	v := e.Actor.Enemy
	return b.Output.Append(fmt.Sprintf("GMN|m%X|%d|p%X|se%X|bg%X|%s|%X|%X|%X|%X|%X|%X|%X|", pos, mode, uint32(e.Fields[0]), uint32(sound), uint32(background), battleNameEscape.Replace(v.Name), uint32(v.Image), uint32(v.Level), max(0, v.HP), uint32(v.MaxHP), max(0, v.FP), uint32(v.MaxFP), flags))
}
