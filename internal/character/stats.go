package character

import (
	"errors"
	"github.com/dsc1025/cg-server/internal/config"
	"math"
	"strconv"
	"strings"
)

type Rates [5][7]float32
type StatRules struct {
	Player, Pet, Enemy Rates
	Max                [18]int32
}

var ErrStatus = errors.New("invalid character status")

func ReadStatRules(p config.Primary) (StatRules, error) {
	var rules StatRules
	defaults := [2][5]string{{"8,1,0.1,0.1,0.1,-0.3,0.8", "2,2,2,0.2,0.2,-0.1,-0.1", "3,2,0.2,0.2,2,-0.1,0.2", "3,2,0.2,2,0.2,0.2,-0.1", "1,10,0.1,0.1,0.1,0.8,-0.3"}, {"8,1,0.2,0.2,0.1,-0.3,0.8", "2,2,2.7,0.3,0.2,-0.1,-0.1", "3,2,0.3,0.3,2,-0.1,0.2", "3,2,0.3,3,0.2,0.2,-0.1", "1,10,0.2,0.2,0.1,0.8,-0.3"}}
	for group, rates := range []*Rates{&rules.Player, &rules.Pet, &rules.Enemy} {
		prefix := [3]string{"char", "pet", "enemy"}[group]
		for i, name := range []string{"vit", "str", "agi", "def", "mag"} {
			text := p[prefix+name+"rate"]
			if text == "" {
				text = defaults[group%2][i]
			}
			commas := strings.Count(text, ",")
			for j := range 7 {
				if j > commas {
					rates[i][j] = rates[i][j-1]
					continue
				}
				text = strings.TrimLeft(text, ",")
				if text == "" {
					return StatRules{}, ErrStatus
				}
				var token string
				token, text, _ = strings.Cut(text, ",")
				v, _ := strconv.ParseFloat(strings.TrimSpace(token), 64)
				rates[i][j] = float32(v)
			}
		}
	}
	for i, name := range []string{"luck", "charisma", "charm", "critical", "counter", "hitrate", "avoid", "poison", "sleep", "stone", "drunk", "confusion", "amnesia", "stamina", "dex", "intelligence", "adm", "rss"} {
		fallback := int32(100)
		if i == 0 {
			fallback = 5
		} else if i >= 16 {
			fallback = 500
		}
		rules.Max[i] = p.Integer("equipmax_"+name, fallback)
	}
	return rules, nil
}

type Status struct {
	Attributes                               [5]int32
	Values                                   [7]int32
	Elements                                 [4]int32
	Modifiers                                [18]int32
	BaseRecovery, Tribe, Special, LevelLimit int32
	Suits                                    []int32
	PeriodicActive                           bool
}

func trunc(v float64) int32 {
	if !(v >= math.MinInt32 && v < 2147483648) {
		return math.MinInt32
	}
	return int32(v)
}
func (r Rates) base(a [5]int32) (out [7]int32) {
	for col := range out {
		var sum float32
		for i, row := range [...]int{0, 1, 3, 2, 4} {
			sum += float32(float32(a[i]) * r[row][col])
		}
		shifted := float64(float64(sum) * 0.01)
		if col < 5 {
			shifted += 20
		} else {
			shifted += 100
		}
		if col < 2 {
			shifted = float64(float32(shifted))
		}
		out[col] = trunc(shifted)
	}
	return
}
func (s *State) effective(limit int32) ([5]int32, error) {
	return s.effectiveFrom(s, limit)
}
func (s *State) effectiveFrom(source *State, limit int32) ([5]int32, error) {
	v := [5]int32{source.Vital, source.Str, source.Tough, source.Quick, source.Magic}
	if s.Level < 10 {
		s.Penalty = 0
	}
	if s.Penalty < 0 || s.Penalty > 5 {
		return v, ErrStatus
	}
	factor := [6]int32{10, 9, 8, 6, 4, 3}[s.Penalty]
	num, den := int32(1), int32(10)
	if limit < source.Level {
		num, den = limit*4+26, (source.Level*4+26)*10
	}
	if den == 0 {
		return v, ErrStatus
	}
	for i, n := range v {
		v[i] = n * factor * num / den
	}
	return v, nil
}
func reduce(n int32, rate float64) int32 {
	base := float32(n)
	return trunc(float64(base - float32(float64(base)*rate)))
}
func (s *Status) injury(n int32) {
	switch {
	case n <= 0:
		return
	case n <= 25:
		s.Modifiers[6] = reduce(s.Modifiers[6], .15)
	case n <= 50:
		s.Modifiers[6] = reduce(s.Modifiers[6], .3)
		s.Values[2] = reduce(s.Values[2], .15)
	case n <= 75:
		s.Modifiers[6] = reduce(s.Modifiers[6], .6)
		s.Values[2] = reduce(s.Values[2], .3)
		s.Values[3] = reduce(s.Values[3], .15)
	default:
		s.Modifiers[6] = 0
		s.Values[2] = reduce(s.Values[2], .6)
		s.Values[3] = reduce(s.Values[3], .3)
		s.Modifiers[3] = reduce(s.Modifiers[3], .5)
	}
}
