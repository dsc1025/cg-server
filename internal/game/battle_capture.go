package game

import (
	"fmt"
	"slices"
	"strconv"
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/config"
)

func (w *World) BindCapture(n *BattleNotices) {
	n.CaptureLeave = w.releaseSpawn
}

func (w *World) CapturePet(b *BattleRuntime, p *Presence, l *character.Login, g character.PetFactory, d *BattleActor) int {
	if w.pets == nil || len(w.pets.entries)-len(w.pets.free) >= w.pets.limit || d.Spawn == nil {
		return -1
	}
	slot := 0
	for slot < 5 && l.Pets[slot] != nil {
		slot++
	}
	if slot == 5 {
		return -1
	}
	g.Roll = b.roll
	pet := g.CapturePet(d.Spawn.BattleEnemy, d.Enemy.HP, d.Enemy.FP)
	if pet == nil {
		return -1
	}
	pet.Fields[54] = d.enemyGold
	pet.Text[3], pet.Text[4], pet.Fields[48] = l.State.CDKey, l.State.Name, l.State.Registration
	if !w.EditAssets(p, l, func(l *character.Login) bool {
		if l.Pets == nil {
			l.Pets = make(map[int]*character.Pet)
		}
		l.Pets[slot] = pet
		return l.RecalculatePet(slot, g.Data, g.Config) == nil
	}) {
		return -1
	}
	return slot
}

func (t battleTargets) useSeal(pos, target, slot int, r captureRules) bool {
	e, a := t.actorAt(pos)
	victim, d := t.actorAt(target)
	if d == nil || a == nil || a.Player == nil || uint32(a.State) < 2 {
		return true
	}
	l, n := a.Player, t.notices
	success, ok := t.captureRoll(a, d, l.Items[slot], r)
	if !ok {
		return false
	}
	captured := 0
	if success {
		if n.CapturePet == nil || n.CaptureLeave == nil || n.CaptureRefresh == nil {
			return false
		}
		pet := n.CapturePet(a.Number, d)
		if n.CaptureMessage != nil {
			n.CaptureMessage(l.State.Name, d.Enemy.Name, pet >= 0)
		}
		if pet >= 0 {
			if l.State.JobAncestry == 90 && l.State.DataFlags1&1 == 0 && d.Flags&1 == 0 && pos != target {
				t.changeFame(a, 50)
			}
			l.State.GetPetCount++
			l.State.CaptureCount++
			n.CaptureLeave(d.Spawn)
			victim.reset()
			ok = n.CaptureRefresh(a.Number, pet)
			captured = 1
		}
	}
	if !t.Output.Append(fmt.Sprintf("ITM|e6|a%X|d%X|%X|", pos, target, captured)) {
		ok = false
	}
	for i, skill := range l.Skills {
		if skill.ID == 69 {
			if !t.gainSkill(e, i, false) {
				ok = false
			}
			break
		}
	}
	return n.EquipmentChange != nil && n.EquipmentChange(a.Number, -1, slot) && ok
}

type captureRules struct {
	jobs            []int32
	rarity, divisor [3]int32
	limit           int32
	invalid         bool
}

func readCaptureRules(cfg config.Primary) captureRules {
	r := captureRules{rarity: [3]int32{0, 150, 300}, divisor: [3]int32{2, 35, 100}, limit: cfg.Integer("sealmaxnormaljobrate", 4)}
	parse := func(key, fallback string, count int) []int32 {
		var out []int32
		for _, s := range strings.Split(strings.TrimSpace(cfg.Text(key, fallback, 1026)), ",") {
			if s == "" {
				continue
			}
			s = strings.TrimLeft(s, " \t\r\n\v\f")
			n := 0
			if len(s) > 0 && (s[0] == '+' || s[0] == '-') {
				n++
			}
			for n < len(s) && s[n] >= '0' && s[n] <= '9' {
				n++
			}
			v, err := strconv.ParseInt(s[:n], 10, 32)
			if err != nil && err.(*strconv.NumError).Err == strconv.ErrRange {
				r.invalid = true
				break
			}
			if key == "sealjobs" && v < 0 {
				continue
			}
			out = append(out, int32(v))
			if len(out) == count {
				break
			}
		}
		return out
	}
	r.jobs = parse("sealjobs", "90", 512)
	fill := func(dst *[3]int32, values []int32) {
		if len(values) > 0 {
			for i := range dst {
				dst[i] = values[min(i, len(values)-1)]
			}
		}
	}
	fill(&r.rarity, parse("sealrarerate", "0,150,300", 3))
	fill(&r.divisor, parse("sealjobrate", "2,35,100", 3))
	return r
}

func (t battleTargets) captureBonus(a *BattleActor) (int32, bool) {
	l := a.Player
	for _, skill := range l.Skills {
		if skill.ID != 69 {
			continue
		}
		level := min(l.State.Level, l.Status.LevelLimit)
		limit := t.data.Skills.Limit(69, l.State.MainJob)
		for i := len(skill.Techs) - 1; i >= 0; i-- {
			tech := inputTech(t.data.Skills, skill.Techs[i])
			if tech == nil || tech.Fields[2] != 69 || tech.Fields[3] > limit || (int64(tech.Fields[3])-1)*10 > int64(level) {
				continue
			}
			_, raw, found := strings.Cut(tech.Text[2], "AR:")
			if !found {
				continue
			}
			var base int32
			fmt.Sscanf(raw, "%d", &base)
			return t.skillOption(a, t.data, tech, "AR:", base)
		}
		break
	}
	return 0, true
}

func (r captureRules) rate(l *character.Login, v BattleView, rarity, resistance, card, bonus int32) (int32, bool) {
	if uint32(rarity) >= 3 || r.invalid {
		return 0, false
	}
	preferred := slices.Contains(r.jobs, l.State.MainJob) || slices.Contains(r.jobs, l.State.JobAncestry)
	value := float32(card) / float32(max(1, resistance))
	value *= float32(bonus + 2*l.Status.Modifiers[0])
	value /= float32(r.rarity[rarity] + v.Level)
	ratio := float32(v.HP) / float32(v.MaxHP)
	value *= 1 - ratio
	if !preferred {
		value /= float32(r.divisor[rarity])
	}
	if value > 0 {
		value += .5
	}
	value = float32(speedInt(value))
	if !preferred && v.Level == 1 && value > float32(r.limit) {
		value = float32(r.limit)
	}
	return speedInt(value), true
}

func (t battleTargets) captureRoll(a, d *BattleActor, card *character.Item, r captureRules) (bool, bool) {
	l := a.Player
	if l == nil || l.State.WhichType != 1 || r.invalid {
		return false, false
	}
	if d.Enemy.Kind != 2 || d.Spawn == nil || d.Spawn.BattleEnemy == nil {
		return false, true
	}
	defs := t.data.Enemies
	if defs == nil || uint(d.Spawn.Index) >= uint(len(defs.Enemies)) {
		return false, false
	}
	def := &defs.Enemies[d.Spawn.Index]
	if def.Fields[10] == 0 || l.State.Level+5 < d.Enemy.Level || d.ActionFlags&0x400 != 0 || uint(def.Base) >= uint(len(defs.Bases)) {
		return false, true
	}
	slot := 0
	for slot < 5 && l.Pets[slot] != nil {
		slot++
	}
	if slot == 5 {
		return false, true
	}
	f := &defs.Bases[def.Base].Fields
	bit := uint32(f[32]) - 1
	if bit >= 1024 || uint32(l.State.Album[bit/32])&(1<<(bit%32)) == 0 || card == nil || card.Fields[45] != 3 {
		return false, true
	}
	var tribe int32
	if n, _ := fmt.Sscanf(card.Text[3], "%d", &tribe); n != 1 || tribe != 10 && tribe != d.Tribe || d.Tribe == 9 {
		return false, true
	}
	strength, ok := t.draw(card.Fields[46], card.Fields[47])
	if !ok {
		return false, false
	}
	bonus, ok := t.captureBonus(a)
	if !ok {
		return false, false
	}
	rate, ok := r.rate(l, d.Enemy, d.enemyGold, f[10], strength, bonus)
	if !ok {
		return false, false
	}
	draw, ok := t.draw(0, 99)
	return ok && draw < rate, ok
}
