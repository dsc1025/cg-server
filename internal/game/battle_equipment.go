package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

type BattleView struct {
	Agility                                                int32
	Kind, Image, Level, Luck, HP, FP, MaxHP, MaxFP, Weapon int32
	Name                                                   string
}

func (b *BattleRuntime) prepareWeapon(a *BattleActor, weapon int32, skills *resource.Skills) {
	b.WeaponClass = weapon
	switch weapon {
	case 4:
		b.Animation = 3
	case 5:
		b.Animation = 1
	case 6:
		b.Animation = 2
	}
	cmd := &a.Commands[0]
	switch cmd.Action {
	case 2500, 2506, 4002, 74:
	default:
		return
	}
	if skills == nil {
		return
	}
	index, ok := skills.TechIndex[cmd.Tech]
	if !ok || index < 0 || index >= len(skills.Techs) {
		return
	}
	tech := &skills.Techs[index]
	if cmd.Action == 74 && tech.Fields[2] != 1003 || tech.Skill < 0 || tech.Skill >= len(skills.Skills) {
		return
	}
	mask := uint32(skills.Skills[tech.Skill].Fields[7])
	if !weaponAllowed(weapon, mask) {
		cmd.Action, cmd.Tech = 4, -1
		a.Modifiers = [8]int32{}
	}
}

func weaponAllowed(weapon int32, mask uint32) bool {
	if weapon < 0 {
		weapon = 7
	}
	return mask == 0 || mask&(1<<(weapon&31)) != 0
}

func PlayerBattleView(l *character.Login) BattleView {
	a, v := &l.State, &l.Status
	weapon := int32(-1)
	for i := 2; i < 4 && i < len(l.Items); i++ {
		if item := l.Items[i]; item != nil && item.Enabled && uint32(item.Fields[3]) < 7 {
			weapon = item.Fields[3]
			break
		}
	}
	return BattleView{Kind: a.WhichType, Image: l.BattleImage(), Level: a.Level, Luck: v.Modifiers[0], HP: a.HP, FP: a.ForcePoint, MaxHP: v.Values[0], MaxFP: v.Values[1], Weapon: weapon, Name: a.Name, Agility: v.Values[4]}
}

func styleWeapon(style int32) int32 {
	if style < 2 || style > 7 {
		return 0
	}
	return [...]int32{1, 2, 4, 3, 6, 5}[style-2]
}

func PetBattleView(p *character.Pet, defs *resource.Enemies) BattleView {
	f, v := &p.Fields, &p.Status
	var style int32
	if defs != nil {
		if i, ok := defs.BaseIndex[f[69]]; ok && i >= 0 && i < len(defs.Bases) {
			style = defs.Bases[i].Style
		}
	}
	return BattleView{Kind: f[0], Image: f[1], Level: f[8], Luck: v.Modifiers[0], HP: f[9], FP: f[10], MaxHP: v.Values[0], MaxFP: v.Values[1], Weapon: styleWeapon(style), Name: p.Text[0], Agility: v.Values[4]}
}

func (v BattleView) Ranged(action, tech int32) bool {
	return v.Kind == 1 && action == 38 && uint32(tech)-0x30e08 <= 10 || uint32(v.Weapon)-4 <= 2
}

func (b *BattleRuntime) draw(lo, hi int32) (int32, bool) {
	if b.roll == nil {
		return 0, false
	}
	if lo > hi {
		lo, hi = hi, lo
	}
	if lo == hi {
		return lo, true
	}
	n := b.roll(int(lo), int(hi))
	return int32(n), n >= int(lo) && n <= int(hi)
}

func (b *BattleRuntime) Surprise(owner *character.Login, sides [2][10]BattleView, independent bool) (int, bool) {
	if owner == nil || owner.State.WhichType != 1 {
		return 0, true
	}
	var levels [2]float32
	var luck, bonus int32
	for side, team := range sides {
		var total, count int32
		for _, v := range team {
			if v.Kind == 0 {
				continue
			}
			count++
			total += v.Level
			if side == 0 {
				luck += v.Luck
			}
		}
		levels[side] = float32(float64(total) / float64(count))
		if side == 0 && count > 0 {
			luck /= count
		}
	}
	for _, item := range owner.Items[:min(8, len(owner.Items))] {
		if item == nil || !item.Enabled || item.Fields[65] <= 0 || item.Fields[45] != 4 {
			continue
		}
		n, ok := b.draw(item.Fields[46], item.Fields[47])
		if !ok {
			return 0, false
		}
		if independent {
			bonus = 100 - (100-min(100, max(0, n)))*(100-bonus)/100
		} else {
			bonus += n
		}
	}
	score := float32(float32(luck)*5) + float32(bonus)
	score += float32((levels[0] - levels[1]) * 0.5)
	if !(score >= -2147483648 && score < 2147483648) {
		return 0, true
	}
	rates := [...][3]int32{
		{90, 55, 1}, {80, 45, 1}, {70, 35, 1}, {60, 30, 1}, {50, 25, 1}, {40, 20, 1}, {30, 15, 1}, {20, 12, 3}, {10, 10, 5}, {1, 8, 7}, {0, 6, 10}, {-1, 6, 15}, {-10, 6, 20}, {-20, 6, 25}, {-30, 6, 30}, {-40, 6, 40}, {-50, 6, 50}, {-60, 6, 60},
	}
	for _, r := range rates {
		if int32(score) < r[0] {
			continue
		}
		n, ok := b.draw(0, 99)
		if !ok {
			return 0, false
		}
		if n < r[1] {
			return 1, true
		}
		if n < r[1]+r[2] && luck != 5 {
			return 2, true
		}
		break
	}
	return 0, true
}
