package character

import (
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/resource"
	"strconv"
)

func (pet *Pet) grow(maxAllocation int, points int32, roll resource.Random) {
	f := &pet.Fields
	spread := 20
	if uint32(f[68]) < 5 {
		spread += int(f[68]) * 10
	}
	var total float64
	for i, weight := range [...]float64{1.2, 1.2, 1.1, 1.1, 1} {
		n := pet.Bonus[i]
		if maxAllocation < 64 {
			n = int32(uint32(f[45]) >> (24 - 6*i) & 63)
		}
		base := float32(float32(n) * 4.2)
		delta := float64(base + float32(float64(roll(-spread, spread))*0.01))
		f[11+i] += trunc(delta)
		total += float64(delta * weight)
	}
	total = total/100 + 6
	if f[8]%3 == 0 {
		total++
	}
	pet.Capacity = trunc(total + float64(pet.Capacity))
	f[42] += points
}

func (l *Login) trainingBonus(d *resource.Skills, cfg config.Primary) int32 {
	for _, skill := range l.Skills {
		if skill.ID != 71 {
			continue
		}
		limit := d.Limit(71, l.State.MainJob)
		for j := len(skill.Techs) - 1; j >= 0; j-- {
			i, ok := d.TechIndex[skill.Techs[j]]
			if !ok {
				continue
			}
			f := d.Techs[i].Fields
			grade := f[3]
			if f[2] != 71 || grade > limit || (grade-1)*10 > min(l.State.Level, l.Status.LevelLimit) {
				continue
			}
			job := int32(-1)
			if idx, ok := d.SkillIndex[71]; ok {
				job = d.Skills[idx].Fields[16]
			}
			if raw := cfg["trainjobrate"]; raw != "" && (job == l.State.MainJob || job == l.State.JobAncestry) {
				rate, _ := strconv.ParseFloat(raw, 32)
				if rate != 1 {
					grade = trunc(float64(float32(grade) * float32(rate)))
				}
			}
			return grade + 1
		}
		break
	}
	return 0
}

func (pet *Pet) AdvanceLevels(owner *Login, d *resource.Data, cfg config.Primary, maximum, maxAllocation int, points int32, roll resource.Random) (int, bool) {
	if pet.Fields[0] != 3 || pet.Fields[8] < 0 || d == nil {
		return 0, false
	}
	pending := *pet
	f := &pending.Fields
	for f[8] < 1<<31-1 {
		required, ok := d.Progression.Experience(false, int(f[8])+1, maximum)
		if !ok {
			return 0, false
		}
		if required < 0 || f[41] < required {
			break
		}
		f[41] -= required
		f[8]++
	}
	gained := int(f[8] - pet.Fields[8])
	if gained == 0 {
		return 0, true
	}
	if roll == nil || owner != nil && d.Skills == nil {
		return 0, false
	}
	var bonus int32
	if owner != nil && owner.State.WhichType == 1 {
		bonus = owner.trainingBonus(d.Skills, cfg)
	}
	for range gained {
		pending.grow(maxAllocation, points, roll)
		if bonus != 0 {
			f[51] = min(10000, max(-10000, f[51]+bonus))
		}
		f[51] = min(10000, max(-10000, f[51]+500))
	}
	*pet = pending
	return gained, true
}
