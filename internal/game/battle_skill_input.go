package game

import (
	"fmt"
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

var commandActions = map[string]int32{
	"TECH_None":                 0,
	"TECH_NormalAttack":         4,
	"TECH_NormalGuard":          1,
	"TECH_ContinuationAttack":   16,
	"TECH_CrossCounter":         42,
	"TECH_Parameter":            17,
	"TECH_Taunt":                4001,
	"TECH_SpiracleShot":         18,
	"TECH_Heal_Magic":           45,
	"TECH_Attack_Magic":         46,
	"TECH_Reflection_Physics":   51,
	"TECH_Absorb_Physics":       52,
	"TECH_Ineffective_Physics":  53,
	"TECH_Reflection_Magic":     55,
	"TECH_Absorb_Magic":         54,
	"TECH_Ineffective_Magic":    56,
	"TECH_BodyGuard":            40,
	"TECH_Dorain":               47,
	"TECH_LpRecovery":           57,
	"TECH_StatusChange":         48,
	"TECH_StatusRecover":        49,
	"TECH_Revive":               50,
	"TECH_Treat_Type":           58,
	"TECH_Reverse_Type":         59,
	"TECH_SpecialGuard":         43,
	"TECH_MagicGuard":           44,
	"TECH_Mikawashi":            41,
	"TECH_Consentration":        60,
	"TECH_Forcecut":             23,
	"TECH_GuardBreak":           22,
	"TECH_GuardBreakEx":         4003,
	"TECH_Steal":                64,
	"TECH_Death":                73,
	"TECH_StatusAttack":         74,
	"TECH_EquipBreakAttack":     75,
	"TECH_GoldAttack":           76,
	"TECH_EnergyDrain":          77,
	"TECH_Bomb":                 78,
	"TECH_Sacrifice":            79,
	"TECH_BloodAttack":          80,
	"TECH_Summon":               81,
	"TECH_Position":             2,
	"TECH_RandomShot":           24,
	"TECH_Assassin":             26,
	"TECH_PanicAttack":          25,
	"TECH_EarthQuake":           82,
	"TECH_Dance":                66,
	"TECH_DefUp":                67,
	"TECH_DefDown":              68,
	"TECH_AtkUp":                69,
	"TECH_AtkDown":              70,
	"TECH_AglUp":                71,
	"TECH_AglDown":              72,
	"TECH_BlastWave":            4000,
	"TECH_Ranbu":                27,
	"TECH_AttackAll":            28,
	"TECH_DetectEnemy":          29,
	"TECH_UrgentAllowance":      30,
	"TECH_UrgentMedic":          31,
	"TECH_IndirectStatusAttack": 32,
	"TECH_AxeBomber":            33,
	"TECH_UltimateAttack":       34,
	"TECH_PickPocket":           35,
	"TECH_RcvUp":                36,
	"TECH_RcvDown":              83,
	"TECH_Parrying":             37,
	"TECH_Provocation":          39,
	"TECH_DelayAttack":          2500,
	"TECH_Wattack":              2501,
	"TECH_FullBodyGuard":        2502,
	"TECH_FirstAttack":          2503,
	"TECH_Copy":                 2505,
	"TECH_Madmax":               2506,
	"TECH_MadmaxEx":             4002,
	"TECH_Acid":                 2600,
	"TECH_MonWind":              2601,
	"TECH_Barrier":              2601,
	"TECH_RiderBreak":           2508,
	"TECH_MagicMissile":         2509,
	"TECH_Rider":                2507,
	"TECH_RiderPet":             2507,
}

func skillTarget(n int32, flags uint32) bool {
	switch {
	case flags&64 != 0:
		return uint32(n) < 20
	case flags&128 != 0:
		return uint32(n)-20 < 20
	case flags&256 != 0:
		return n == 40 || n == 41
	case flags&512 != 0:
		return n == 42
	}
	return true
}

func inputTech(d *resource.Skills, id int32) *resource.Tech {
	if d == nil || id < 0 {
		return nil
	}
	i, ok := d.TechIndex[id]
	if !ok || i < 0 || i >= len(d.Techs) {
		return nil
	}
	return &d.Techs[i]
}

func handlerCommand(t *resource.Tech, target int32, ridingPet bool) (resource.Command, bool) {
	cmd := resource.Command{Target: target, Tech: -1}
	if t == nil {
		return cmd, false
	}
	action, ok := commandActions[t.Text[1]]
	if !ok {
		return cmd, false
	}
	cmd.Action = action
	if action != 0 {
		cmd.Tech = t.Fields[0]
	}
	if t.Text[1] == "TECH_RiderPet" && !ridingPet {
		cmd.Action = 0
	}
	return cmd, true
}

func (b *BattleRuntime) skillInput(owner, a *BattleActor, op byte, args [3]int32, count int, d *resource.Data, out *BattleSubmission) (resource.Command, bool) {
	l := owner.Player
	slot, grade, target := args[0], args[1], args[2]
	if op == 'W' {
		target = grade
		if count < 2 {
			target = -1
		}
		both := target == -1 || target == 255
		if !both && uint32(slot) < 10 && a.Pet.Skills[slot] != -1 && d.Skills != nil {
			t := inputTech(d.Skills, a.Pet.Skills[slot])
			cost := a.Cost
			if a.State != 2 || cost < 0 {
				base := int32(-1)
				if prev := inputTech(d.Skills, a.Commands[0].Tech); prev != nil {
					base = prev.Fields[8]
				}
				if d.Crafting == nil && len(l.Status.Suits) > 0 {
					return resource.Command{}, false
				}
				rate, err := l.PetCostRate(d, b.roll)
				if err != nil {
					return resource.Command{}, false
				}
				cost = character.PetSkillCost(base, rate)
				if a.State == 2 {
					a.Cost = cost
				}
			}
			if t != nil && a.Pet.Fields[10] >= cost && skillTarget(target, uint32(t.Fields[5])) {
				if c, ok := handlerCommand(t, target, owner.Mount == a); ok {
					return c, true
				}
			}
		}
		pass := resource.Command{Target: target, Tech: -1}
		if a.Commands[0].Action == -1 {
			a.Commands[0] = pass
			if owner.Mount != a {
				a.State = 3
			}
		} else {
			a.Commands[1] = pass
			a.State = 3
		}
		if both && owner.Mount == a {
			a.Commands[1] = pass
			a.State = 3
		}
		return pass, false
	}
	if count < 3 || uint32(target) > 42 {
		target = -1
	}
	pass := resource.Command{Target: target, Tech: -1}
	if d.Skills == nil || slot < 0 || int(slot) >= len(l.Skills) {
		return pass, true
	}
	learned := &l.Skills[slot]
	idx, ok := d.Skills.SkillIndex[learned.ID]
	if !ok || idx < 0 || idx >= len(d.Skills.Skills) {
		return pass, true
	}
	skill := &d.Skills.Skills[idx]
	category := skill.Fields[2]
	if grade < 0 || int(grade) >= len(learned.Techs) {
		return pass, true
	}
	t := inputTech(d.Skills, learned.Techs[grade])
	if t == nil {
		return pass, true
	}
	if category == 4 {
		if uint32(target) >= 20 || !weaponAllowed(PlayerBattleView(l).Weapon, uint32(skill.Fields[7])) {
			return pass, true
		}
	} else if (t.Fields[3]-1)*10 > min(l.State.Level, l.Status.LevelLimit) || !skillTarget(target, uint32(t.Fields[5])) {
		return pass, true
	}
	if category != 1 && category != 3 && category != 4 {
		return pass, false
	}
	if d.Skills.Limit(t.Fields[2], l.State.MainJob) < t.Fields[3] {
		return pass, true
	}
	if t.Text[1] == "TECH_Metamorphosis" {
		out.WorkFailure = skill
		return pass, true
	}
	cmd, _ := handlerCommand(t, target, false)
	return cmd, true
}

func (b *BattleRuntime) replaceSkill(a *BattleActor, cmd resource.Command, d *resource.Data) (resource.Command, bool) {
	if d.Crafting == nil || d.Skills == nil || len(a.Player.Status.Suits) == 0 {
		return cmd, false
	}
	slot := 0
	if a.Commands[0].Action != -1 {
		slot = 1
	}
	if a.SelectedSuit[slot] >= 0 {
		return cmd, false
	}
	id := cmd.Tech
	if id < 0 {
		id = 7300
	}
	original := inputTech(d.Skills, id)
	a.SuitCost = 0
	if original != nil {
		a.SuitCost = a.Player.SkillCost(original, d.Skills)
	}
	for _, active := range a.Player.Status.Suits {
		for i := range d.Crafting.Suits {
			suit := &d.Crafting.Suits[i]
			f := &suit.Fields
			if f[0] != active {
				continue
			}
			if f[1] != 1 {
				break
			}
			text := suit.Text[1]
			if f[2] == 1 {
				if id != f[3] {
					break
				}
			} else {
				if original == nil || f[3] != original.Fields[2] || original.Fields[3] < 1 {
					break
				}
				options := strings.Split(text, ",")
				if int(original.Fields[3]) > len(options) {
					break
				}
				text = options[original.Fields[3]-1]
			}
			var replacement int32
			if _, err := fmt.Sscanf(text, "%d", &replacement); err != nil && f[2] != 1 {
				break
			}
			c, ok := handlerCommand(inputTech(d.Skills, replacement), cmd.Target, false)
			if !ok {
				break
			}
			n, ok := b.draw(0, 100)
			if !ok || n > f[4] {
				break
			}
			a.SelectedSuit[slot], a.OriginalTech[slot] = i, id
			return c, true
		}
	}
	return cmd, false
}
