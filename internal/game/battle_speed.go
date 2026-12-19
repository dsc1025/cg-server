package game

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/resource"
	"math"
	"strings"
)

type BattleRules struct {
	capture                                                captureRules
	fame                                                   fameBounds
	MaximumLevel                                           int
	StatusResistanceMode                                   uint32
	PoisonRate, DrunkRate                                  float32
	Doctors, Nurses                                        []int32
	Magic                                                  magicRules
	MaxCounter                                             int
	ComboRate                                              float32
	RandomShot                                             []float32
	CriticalMode, ElementRate, ElementLimit, RescuePercent int32
	CriticalRate                                           float32
	Threshold                                              int32
	ExcessRate                                             float32
	NormalChance, DuelChance                               int
}

func ReadBattleRules(cfg config.Primary) BattleRules {
	if cfg == nil {
		cfg = config.Primary{}
	}
	number := func(key, fallback string) float32 {
		var rate float64
		fmt.Sscanf(cfg.Text(key, fallback, 64), "%f", &rate)
		return float32(rate)
	}
	parts := strings.Split(cfg.Text("randomshotdamage", "0.45,0.30,0.15,0.05", 4096), ",")
	// Native combo_factor_count counts separators, excluding the last element.
	factors := make([]float32, uint8(len(parts)-1))
	for i, part := range parts {
		if part == "" {
			factors = nil
			break
		}
		if i < len(factors) {
			var value float64
			fmt.Sscanf(part, "%f", &value)
			factors[i] = float32(value)
		}
	}
	return BattleRules{fame: readFameBounds(cfg), MaximumLevel: int(cfg.Integer("maxlevel", 130)), Doctors: aidJobs(cfg.Text("doctorjobs", "440", 4096)), Nurses: aidJobs(cfg.Text("nursejobs", "430", 4096)), MaxCounter: int(cfg.Integer("maxcounter", 10)), ComboRate: number("comborate", "0.1"), RandomShot: factors, Threshold: cfg.Integer("cap241", 241), ExcessRate: number("cap241rate", "0.3"),
		capture:    readCaptureRules(cfg),
		PoisonRate: number("poisondamagerate", "0.2"), DrunkRate: number("drunkdamagerate", "0.05"),
		StatusResistanceMode: uint32(cfg.Integer("statusresistancemode", 0)),
		CriticalMode:         cfg.Integer("criticaldmgmode", 0), CriticalRate: number("criticalrate", "1.5"),
		ElementRate: cfg.Integer("attackattrrate", 30), ElementLimit: cfg.Integer("attackmaxsumattr", 0), RescuePercent: 15, Magic: readMagicRules(cfg, number)}
}

func (b *BattleRuntime) skillOption(a *BattleActor, d *resource.Data, tech *resource.Tech, marker string, base int32) (int32, bool) {
	if a.Player == nil || len(a.Player.Status.Suits) == 0 {
		return base, true
	}
	if d.Crafting == nil || len(a.Player.Status.Suits) > 16 {
		return 0, false
	}
	for _, id := range a.Player.Status.Suits {
		for i := range d.Crafting.Suits {
			set := &d.Crafting.Suits[i]
			f := &set.Fields
			if f[0] != id {
				continue
			}
			if f[1] != 0 || f[2] == 0 && f[3] != tech.Fields[2] || f[2] == 1 && f[3] != tech.Fields[0] {
				break
			}
			draw, ok := b.draw(0, 100)
			if !ok {
				return 0, false
			}
			if draw > f[4] {
				break
			}
			a.SelectedSuit[0] = i
			var delta int32
			if _, raw, found := strings.Cut(set.Text[1], marker); found {
				fmt.Sscanf(raw, "%d", &delta)
			}
			return base + delta, true
		}
	}
	return base, true
}

func speedInt(value float32) int32 {
	if !(value >= math.MinInt32 && value < 2147483648) {
		return math.MinInt32
	}
	return int32(value)
}

func (b *BattleRuntime) actionSpeed(a *BattleActor, e *BattleEntry, secondary, mode int, d *resource.Data, rules BattleRules) (int32, bool) {
	v, _ := a.view(d.Enemies)
	var adjust int32
	first := a.Commands[0].Action
	switch first {
	case 9, 6:
		adjust = 50
	case 3:
		adjust = -50
	case 4:
	default:
		if index, ok := d.Skills.TechIndex[a.Commands[secondary].Tech]; ok {
			if index < 0 || index >= len(d.Skills.Techs) {
				return 0, false
			}
			tech := &d.Skills.Techs[index]
			if _, raw, found := strings.Cut(tech.Text[2], "AS:"); found {
				if n, _ := fmt.Sscanf(raw, "%d", &adjust); n != 1 {
					return 0, false
				}
				adjust, ok = b.skillOption(a, d, tech, "AS:", adjust)
				if !ok {
					return 0, false
				}
			}
		}
	}
	if mode == 5 {
		return b.draw(0, 500)
	}
	if mode >= 2 {
		return b.draw(501, 1000)
	}
	maximum := float32(v.MaxHP) + float32(v.MaxFP)
	if maximum == 0 {
		return math.MinInt32, true
	}
	agility := float32(v.Agility)
	if e != nil && e.Fields[56] != 0 {
		change := float64(float32(e.Fields[56])) * 0.01
		agility = float32(float64(change*float64(agility)) + float64(agility))
	}
	agility = max(0, agility)
	if cap := float32(rules.Threshold); agility > cap {
		agility = float32((agility-cap)*rules.ExcessRate) + cap
	}
	factor := 2 - (float32(v.HP)+float32(v.FP))/maximum
	speed := agility*0.5 + 50
	speed += float32(speedInt(float32(v.Luck)) * 5)
	speed += float32(adjust)
	speed -= 50
	speed = float32(speed * factor)
	if first != 2500 && a.Commands[secondary].Action != 2500 {
		speed += 1000
	}
	if secondary == 1 {
		speed -= 600
	}
	return speedInt(speed), true
}
