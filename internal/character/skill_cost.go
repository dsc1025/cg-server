package character

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
)

func (l *Login) SkillCost(tech *resource.Tech, d *resource.Skills) int32 {
	index, ok := d.SkillIndex[tech.Fields[2]]
	if !ok {
		return 0
	}
	f := d.Skills[index].Fields
	amount := tech.Fields[8]
	for _, skill := range l.Skills {
		if skill.ID == f[0] {
			rate := max(1, 100-skill.CostAdjustment)
			amount = trunc(float64(float32(rate)) * 0.01 * float64(amount))
			break
		}
	}
	job := f[16]
	if uint32(job)-200 > 0x117 && job != 1010 && job != 0 && job == l.State.JobAncestry {
		if amount != 1 {
			amount = max(0, amount/2)
		}
	}
	return amount
}

func (l *Login) RidingSteps(pet *Pet, tech *resource.Tech, d *resource.Data, roll resource.Random) (int32, bool) {
	if l.RidingLevel() <= 0 || pet == nil || pet.Fields[56] != 0 {
		return 0, false
	}
	known := false
	for _, id := range pet.Skills {
		if id >= 40330 && id <= 40332 {
			known = true
		}
	}
	ride, ok := d.Growth.Rides[pet.Fields[2]]
	if !known || !ok || ride[0] == -1 {
		return 0, false
	}
	rate := int32(100)
	if _, text, ok := strings.Cut(tech.Text[2], "CH:"); ok {
		if _, err := fmt.Sscanf(text, "%d", &rate); err != nil {
			return 0, false
		}
	suits:
		for _, id := range l.Status.Suits {
			for _, suit := range d.Crafting.Suits {
				f := suit.Fields
				if f[0] != id || f[1] != 0 || f[2] == 0 && f[3] != tech.Fields[2] || f[2] == 1 && f[3] != tech.Fields[0] {
					continue
				}
				if int32(roll(0, 100)) > f[4] {
					break
				}
				if _, text, ok := strings.Cut(suit.Text[1], "CH:"); ok {
					var delta int32
					fmt.Sscanf(text, "%d", &delta)
					rate += delta
				}
				break suits
			}
		}
	}
	return max(20, pet.Loyalty) * rate / 100, true
}
