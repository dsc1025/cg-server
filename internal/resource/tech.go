package resource

import "strings"

var handlers = []struct {
	name string
	kind int32
}{
	{"TECH_None", 0},
	{"TECH_NormalAttack", 4},
	{"TECH_NormalGuard", 1},
	{"TECH_ContinuationAttack", 16},
	{"TECH_CrossCounter", 42},
	{"TECH_Parameter", 17},
	{"TECH_Taunt", 4001},
	{"TECH_SpiracleShot", 18},
	{"TECH_Metamorphosis", 0},
	{"TECH_Heal_Magic", 45},
	{"TECH_Attack_Magic", 46},
	{"TECH_Reflection_Physics", 51},
	{"TECH_Absorb_Physics", 52},
	{"TECH_Ineffective_Physics", 53},
	{"TECH_Reflection_Magic", 55},
	{"TECH_Absorb_Magic", 54},
	{"TECH_Ineffective_Magic", 56},
	{"TECH_BodyGuard", 40},
	{"TECH_Dorain", 47},
	{"TECH_LpRecovery", 57},
	{"TECH_StatusChange", 48},
	{"TECH_MergeItem", 0},
	{"TECH_JudgeItem", 0},
	{"TECH_MarkItem", 0},
	{"TECH_RepairItem", 0},
	{"TECH_StatusRecover", 49},
	{"TECH_NormalAttack", 4},
	{"TECH_NormalGuard", 1},
	{"TECH_Revive", 50},
	{"TECH_Treat_Type", 58},
	{"TECH_Reverse_Type", 59},
	{"TECH_SpecialGuard", 43},
	{"TECH_MagicGuard", 44},
	{"TECH_Mikawashi", 41},
	{"TECH_Consentration", 60},
	{"TECH_Forcecut", 23},
	{"TECH_GuardBreak", 22},
	{"TECH_GuardBreakEx", 4003},
	{"TECH_Steal", 64},
	{"TECH_Allowance", 0},
	{"TECH_MedicalTreatment", 0},
	{"TECH_Death", 73},
	{"TECH_StatusAttack", 74},
	{"TECH_EquipBreakAttack", 75},
	{"TECH_GoldAttack", 76},
	{"TECH_EnergyDrain", 77},
	{"TECH_Bomb", 78},
	{"TECH_Sacrifice", 79},
	{"TECH_BloodAttack", 80},
	{"TECH_Summon", 81},
	{"TECH_Position", 2},
	{"TECH_Lumb", 0},
	{"TECH_Hunting", 0},
	{"TECH_Mining", 0},
	{"TECH_Cutting", 0},
	{"TECH_RandomShot", 24},
	{"TECH_Assassin", 26},
	{"TECH_PanicAttack", 25},
	{"TECH_EarthQuake", 82},
	{"TECH_Dance", 66},
	{"TECH_DefUp", 67},
	{"TECH_DefDown", 68},
	{"TECH_AtkUp", 69},
	{"TECH_AtkDown", 70},
	{"TECH_AglUp", 71},
	{"TECH_AglDown", 72},
	{"TECH_BlastWave", 4000},
	{"TECH_StatusResistance", 8001},
	{"TECH_DeadRun", 8002},
	{"TECH_AppendJewel", 0},
	{"TECH_Ranbu", 27},
	{"TECH_AttackAll", 28},
	{"TECH_DetectEnemy", 29},
	{"TECH_UrgentAllowance", 30},
	{"TECH_UrgentMedic", 31},
	{"TECH_IndirectStatusAttack", 32},
	{"TECH_AxeBomber", 33},
	{"TECH_UltimateAttack", 34},
	{"TECH_PickPocket", 35},
	{"TECH_RcvUp", 36},
	{"TECH_RcvDown", 83},
	{"TECH_Parrying", 37},
	{"TECH_Provocation", 39},
	{"TECH_DelayAttack", 2500},
	{"TECH_Wattack", 2501},
	{"TECH_FullBodyGuard", 2502},
	{"TECH_FirstAttack", 2503},
	{"TECH_Copy", 2505},
	{"TECH_Madmax", 2506},
	{"TECH_MadmaxEx", 4002},
	{"TECH_Acid", 2600},
	{"TECH_MonWind", 2601},
	{"TECH_Barrier", 2601},
	{"TECH_Rider", 2507},
	{"TECH_RiderPet", 2507},
	{"TECH_RiderBreak", 2508},
	{"TECH_MagicMissile", 2509},
}

func (c *Skills) tech(raw string) {
	var t Tech
	reset := func() { t = Tech{Handler: -1, Skill: -1}; fill(t.Fields[:], -1); fill(t.Parameters[:], -1) }
	reset()
	rows(raw, 256, func(f []string) {
		for i, v := range f[:min(len(f), 3)] {
			t.Text[i] = clip(v, 255)
		}
		if len(f) > 3 {
			columns(f[3:], t.Fields[:])
		}
		if len(f) < 15 {
			return
		}
		if s, ok := c.SkillIndex[t.Fields[2]]; ok {
			t.Skill = s
			c.Skills[s].Techs = append(c.Skills[s].Techs, len(c.Techs))
		}
		for i, h := range handlers {
			if h.name == t.Text[1] {
				t.Handler = i
				t.Type = h.kind
				break
			}
		}
		id := t.Fields[0]
		if id >= 8900 && id <= 8903 {
			left, right, ok := strings.Cut(t.Text[2], "|")
			t.Parameters[0] = max(0, decimal(left))
			t.Parameters[1] = 1
			if ok {
				t.Parameters[1] = max(0, decimal(right))
			}
			t.Parameters[2] = t.Parameters[1]
		}
		if id >= 0 {
			c.TechIndex[id] = len(c.Techs)
		}
		c.Techs = append(c.Techs, t)
		reset()
	})
}
