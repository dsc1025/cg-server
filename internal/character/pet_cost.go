package character

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
)

func (l *Login) PetCostRate(d *resource.Data, roll resource.Random) (int32, error) {
	rate := int32(1000)
	limit := d.Skills.Limit(71, l.State.MainJob)
	for _, skill := range l.Skills {
		if skill.ID != 71 {
			continue
		}
		for j := len(skill.Techs) - 1; j >= 0; j-- {
			index, ok := d.Skills.TechIndex[skill.Techs[j]]
			if !ok {
				continue
			}
			tech := &d.Skills.Techs[index]
			f := tech.Fields
			if f[2] != 71 || f[3] > limit || (f[3]-1)*10 > min(l.State.Level, l.Status.LevelLimit) {
				continue
			}
			_, text, ok := strings.Cut(tech.Text[2], "AR:")
			if !ok {
				continue
			}
			fmt.Sscanf(text, "%d", &rate)
			for _, id := range l.Status.Suits {
				for i := range d.Crafting.Suits {
					s := &d.Crafting.Suits[i]
					v := s.Fields
					if v[0] != id || v[1] != 0 || v[2] == 0 && v[3] != f[2] || v[2] == 1 && v[3] != f[0] {
						continue
					}
					if roll == nil {
						return 0, ErrStatus
					}
					n := roll(0, 100)
					if n < 0 || n > 100 {
						return 0, ErrStatus
					}
					if int32(n) > v[4] {
						break
					}
					var delta int32
					if _, value, ok := strings.Cut(s.Text[1], "AR:"); ok {
						fmt.Sscanf(value, "%d", &delta)
					}
					return rate + delta, nil
				}
			}
			return rate, nil
		}
		break
	}
	return rate, nil
}
func PetSkillCost(base, rate int32) int32 { return trunc(float64(float32(base)*float32(rate)) * .001) }
