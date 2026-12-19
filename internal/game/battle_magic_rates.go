package game

import "github.com/dsc1025/cg-server/internal/config"

type magicRules struct {
	maxLevel, criticalScale, elementRate, elementLimit                 int32
	critical                                                           bool
	criticalDamage                                                     float32
	playerBase, playerStep, otherBase, otherStep, bonusBase, bonusStep int32
	playerLimit, otherLimit, bonusLimit, ridingLimit                   float32
}

func readMagicRules(cfg config.Primary, number func(string, string) float32) magicRules {
	level := cfg.Integer("maxtechlevel", 11)
	if level < 0 {
		level = 11
	}
	return magicRules{
		maxLevel: min(level, 30), critical: cfg.Integer("magiccrit", 0) != 0, criticalScale: cfg.Integer("magiccritrate", 100), criticalDamage: number("magiccritdmgrate", "1.25"),
		elementRate: cfg.Integer("magicattrrate", 35), elementLimit: cfg.Integer("magicmaxsumattr", 0),
		playerBase: cfg.Integer("magicbasedesired", 123), playerStep: cfg.Integer("magicdesiredperlv", 20),
		otherBase: cfg.Integer("magicbasedesiredpet", 123), otherStep: cfg.Integer("magicdesiredperlvpet", 20),
		bonusBase: cfg.Integer("magicbaseadm", 10), bonusStep: cfg.Integer("magicadmperlv", 30),
		playerLimit: number("magicmaxmagicpowerrate", "0.8"), otherLimit: number("magicmaxmagicpowerratepet", "0.8"),
		bonusLimit: number("magicmaxmagicadmrate", "0.4"), ridingLimit: number("magicmaxmagicadmratepet", "0.2"),
	}
}

func magicSpiritRate(player bool, spirit, target int32) float32 {
	p := speedInt(float32(max(1, spirit)) / float32(max(1, target)) * 100)
	for i, threshold := range [...]int32{120, 114, 106, 98, 90, 80, 70} {
		if p >= threshold {
			if player {
				return [...]float32{1.1, 1, .9, .7, .6, .4, .3}[i]
			}
			return [...]float32{1.1, 1.1, 1.05, .95, .9, .7, .6}[i]
		}
	}
	if player {
		return .1
	}
	return .4
}

func magicRound(value, limit float32) float32 {
	rounded := float32(speedInt(float32(float64(value)+.005)*100)) / 100
	return max(0, min(limit, rounded))
}

func (m magicRules) amount(kind, spirit, target, tech, grade, bonus int32, riding bool, riderBonus, base int32) int32 {
	level, desired, step, limit := max(0, tech%10), m.otherBase, m.otherStep, m.otherLimit
	if kind == 1 {
		level, desired, step, limit = max(0, grade-1), m.playerBase, m.playerStep, m.playerLimit
	}
	rate := magicRound(float32(max(1, spirit))/float32(desired+step*level)*limit, limit)
	if kind == 1 || kind == 3 && riding {
		cap := m.bonusLimit
		if kind != 1 {
			bonus, cap = riderBonus, m.ridingLimit
		}
		extra := float32(bonus-(m.bonusBase+m.bonusStep*level)) / float32(level+1) / 10
		if kind != 1 {
			extra *= .5
		}
		rate += magicRound(extra, cap)
	}
	rate = rate * magicSpiritRate(kind == 1, spirit, target) * 100 / 100
	return speedInt(float32(base) * rate)
}
