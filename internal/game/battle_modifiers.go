package game

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
)

func (b *BattleRuntime) modifiers(a *BattleActor, d *resource.Data) (int32, bool) {
	cmd := a.Commands[0]
	values, counter := a.Values, a.Counter
	switch {
	case a.Player != nil:
		values, counter = a.Player.Status.Values, a.Player.Status.Modifiers[4]
	case a.Pet != nil:
		values, counter = a.Pet.Status.Values, a.Pet.Status.Modifiers[4]
	default:
		values[4] = a.Enemy.Agility
	}
	var mods [8]int32
	index, found := d.Skills.TechIndex[cmd.Tech]
	if cmd.Action == 9 || cmd.Tech < 0 || !found {
		a.Values, a.Counter, a.Modifiers, a.modified = values, counter, mods, true
		return 1, true
	}
	if index < 0 || index >= len(d.Skills.Techs) {
		return 0, false
	}
	tech := &d.Skills.Techs[index]
	var parsed int32
	option := func(key string) (bool, bool) {
		_, text, present := strings.Cut(tech.Text[2], key)
		if !present {
			return false, true
		}
		fmt.Sscanf(text, "%d", &parsed)
		var ok bool
		parsed, ok = b.skillOption(a, d, tech, key, parsed)
		return true, ok
	}
	for i, key := range [...]string{"DR:", "MR:", "TR:", "QR:", "RR:", "CO:", "HR:", "CR:", "AV:"} {
		if i == 4 && uint32(tech.Fields[2])-64 < 3 {
			continue
		}
		has, ok := option(key)
		if !ok {
			return 0, false
		}
		if !has {
			continue
		}
		switch i {
		case 0, 1, 2, 3, 4:
			field := [...]int{3, 5, 2, 4, 6}[i]
			change := float32(float64(float32(parsed)) * 0.01 * float64(values[field]))
			if i != 4 {
				mods[[...]int{1, 3, 0, 2}[i]] = speedInt(change)
			}
			if i == 1 || i == 3 || i == 4 {
				values[field] = speedInt(float32(values[field]) + change)
			}
		case 5:
			counter = max(0, counter)
			n := speedInt(float32(parsed))
			has, ok = option("CM:")
			if !ok {
				return 0, false
			}
			if has {
				n, ok = b.draw(n, parsed)
				if !ok {
					return 0, false
				}
			}
			mods[7] = n
		case 6:
			mods[5] = parsed
		case 7:
			mods[4] = parsed
		case 8:
			mods[6] = parsed
		}
	}
	low, high := int32(1), int32(1)
	has, ok := option("AN:")
	if !ok {
		return 0, false
	}
	if has {
		low = parsed
	}
	has, ok = option("AM:")
	if !ok {
		return 0, false
	}
	if has {
		high = parsed
	}
	count := low
	if cmd.Action == 16 && uint32(tech.Fields[3])-5 >= 6 {
		n, valid := b.draw(low, high*2)
		if !valid {
			return 0, false
		}
		count = high
		if n != low {
			if n > 0 && n%2 != 0 {
				n++
			}
			count = n / 2
		}
	} else if cmd.Action == 16 || has {
		count, ok = b.draw(low, high)
		if !ok {
			return 0, false
		}
	}
	a.Values, a.Counter, a.Modifiers, a.modified = values, counter, mods, true
	return min(count, 40), true
}
