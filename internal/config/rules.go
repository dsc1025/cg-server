package config

import "time"

type Lottery struct {
	GoldFast bool
	PetFast  bool
	ItemFast bool
}

type Rules struct {
	Lottery        Lottery
	ItemDeleteTime time.Duration
	SkillSlots     int32
}

const (
	defaultSkillSlots = 15
	maxSkillSlots     = 30
)

// ResolveRules consumes parsed settings, keeping setup keys separate from primary keys.
func ResolveRules(primary, setup map[string]int32) Rules {
	slots, found := primary["maxskillnum"]
	if !found || slots < 0 {
		slots = defaultSkillSlots
	}
	return Rules{
		Lottery: Lottery{
			GoldFast: primary["lotterygoldfastmode"] != 0,
			PetFast:  primary["lotterypetfastmode"] != 0,
			ItemFast: primary["lotteryitemfastmode"] != 0,
		},
		ItemDeleteTime: time.Duration(uint32(setup["Itemdeletetime"])) * time.Second,
		SkillSlots:     min(slots, maxSkillSlots),
	}
}

func (p Primary) Rules(setup Setup) Rules {
	values := make(map[string]int32)
	for _, k := range []string{"maxskillnum", "lotterygoldfastmode", "lotterypetfastmode", "lotteryitemfastmode"} {
		if p[k] != "" {
			values[k] = p.Integer(k, 0)
		}
	}
	return ResolveRules(values, map[string]int32{"Itemdeletetime": setup.Numbers["itemdeletetime"]})
}
