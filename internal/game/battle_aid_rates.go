package game

import (
	"fmt"
	"math"
	"slices"
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
)

func aidJobs(raw string) []int32 {
	var jobs []int32
	for raw != "" && len(jobs) < 512 {
		var part string
		part, raw, _ = strings.Cut(raw, ",")
		var id int64
		fmt.Sscanf(part, "%d", &id)
		if id >= 0 && id <= math.MaxInt32 {
			jobs = append(jobs, int32(id))
		}
	}
	return jobs
}

func aidCategory(l *character.Login, jobs []int32, itemID int32) int {
	if l.State.JobAncestry == 480 {
		return 2
	}
	if !slices.Contains(jobs, l.State.JobAncestry) && !slices.Contains(jobs, l.State.MainJob) {
		return 0
	}
	for _, item := range l.Items[:min(len(l.Items), 8)] {
		if item != nil && item.Fields[0] == itemID {
			return 2
		}
	}
	return 1
}

func surgeryBand(injury int32) int {
	switch {
	case uint32(injury) <= 25:
		return 1
	case uint32(injury) <= 50:
		return 2
	case uint32(injury) <= 75:
		return 3
	default:
		return 4
	}
}

var aidRates = [3][10]int32{
	{50, 45, 40, 35, 30, 25, 20, 15, 10, 5},
	{75, 69, 63, 57, 51, 45, 39, 33, 27, 21},
	{99, 92, 85, 78, 71, 64, 57, 50, 43, 33},
}

var surgeryFailure = [3][4][10]int32{
	{
		{50, 45, 40, 35, 30, 25, 20, 15, 10, 5},
		{85, 75, 70, 67, 63, 60, 57, 45, 35, 20},
		{99, 84, 74, 70, 66, 62, 58, 54, 50, 45},
		{99, 99, 99, 99, 99, 90, 85, 82, 79, 70},
	}, {
		{35, 30, 25, 20, 15, 10, 5, 1, 1, 1},
		{55, 45, 40, 35, 32, 29, 26, 20, 15, 5},
		{80, 65, 55, 52, 49, 46, 43, 40, 30, 20},
		{90, 80, 76, 72, 68, 64, 60, 56, 50, 40},
	}, {
		{15, 10, 5, 1, 1, 1, 1, 1, 0, 0},
		{30, 25, 21, 18, 16, 13, 9, 5, 1, 1},
		{55, 50, 45, 40, 35, 33, 31, 29, 20, 10},
		{80, 70, 65, 60, 55, 50, 45, 40, 30, 20},
	},
}

func aidWeight(band int, power, intelligence int32) float64 {
	if band == 0 {
		return float64(power)*.5 + float64(intelligence)*.5
	}
	return float64(power)*.16 + float64(intelligence)*.84
}

func aidRate(category, band int, grade, option, sequence, power, intelligence int32) (int32, bool) {
	value := option
	if value < 0 {
		if grade < 1 {
			return 0, false
		}
		i := min(grade, 10) - 1
		if band == 0 {
			value = aidRates[category][i]
		} else {
			value = 100 - surgeryFailure[category][band-1][i]
		}
	}
	if category == 1 {
		value += sequence
	}
	value *= 100
	if power < 50 && intelligence < 50 {
		value = damageInt(float64(value) - aidWeight(band, 50-power, 50-intelligence)*.1)
	}
	return value, true
}

func aidAmount(band int, grade, option, power, intelligence int32) (int32, bool) {
	value := option
	if value < 0 {
		if grade < 1 {
			return 0, false
		}
		i := min(grade, 10) - 1
		if band == 0 {
			value = [10]int32{30, 60, 100, 100, 200, 268, 312, 432, 580, 900}[i]
		} else {
			value = [10]int32{25, 30, 35, 40, 45, 50, 55, 60, 65, 100}[i]
		}
	}
	if power > 50 && intelligence > 50 {
		value = damageInt((aidWeight(band, power-50, intelligence-50)*.001 + 1) * float64(value))
	}
	return value, true
}
