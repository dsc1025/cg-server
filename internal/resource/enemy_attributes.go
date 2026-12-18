package resource

type EnemyAttributes struct {
	Allocation, Attributes [5]int32
	Packed, Rank           int32
}

func EnemyAllocation(maxDrop int, shuffle, roll Random) (uint32, bool) {
	if maxDrop <= 0 {
		return 0x44444, true
	}
	if shuffle == nil || roll == nil {
		return 0, false
	}
	maxDrop = min(maxDrop, 20)
	weights := [21]int{1}
	for range 5 {
		for i := 20; i > 0; i-- {
			for j := 1; j <= min(4, i); j++ {
				weights[i] += weights[i-j]
			}
		}
	}
	for i := 1; i <= 20; i++ {
		weights[i] += weights[i-1]
	}
	draw := roll(0, weights[maxDrop]-1)
	if draw < 0 || draw >= weights[maxDrop] {
		return 0, false
	}
	remaining := maxDrop
	for remaining > 0 && weights[remaining-1] >= draw {
		remaining--
	}
	if remaining == 0 {
		return 0x44444, true
	}
	order := [5]int{0, 1, 2, 3, 4}
	for i := 1; i < 5; i += 2 {
		upper := (i+1)*(i+2) - 1
		pair := shuffle(0, upper)
		if pair < 0 || pair > upper {
			return 0, false
		}
		a, b := pair/(i+2), pair%(i+2)
		order[i], order[a] = order[a], order[i]
		order[i+1], order[b] = order[b], order[i+1]
	}
	var packed uint32
	for _, slot := range order {
		drop := 0
		if remaining > 0 {
			limit := min(remaining, 4)
			drop = roll(0, limit)
			if drop < 0 || drop > limit {
				return 0, false
			}
			remaining -= drop
		}
		packed |= uint32(4-drop) << (slot * 4)
	}
	return packed, true
}
func (b EnemyBase) InitialAttributes(steps int32, growthRoll int, allocation uint32, bonus [10]int, limit int32, guardian bool) (EnemyAttributes, bool) {
	var out EnemyAttributes
	if growthRoll < 5 || growthRoll > 10 {
		return out, false
	}
	base := float64(b.Fields[2])
	if guardian {
		base = float64(float32(base))
	}
	growth := float32(base - float64(float64(growthRoll)*0.1))
	scale := float32(float32(steps)*growth) + float32(b.Fields[1])
	var total int32
	var v [5]int32
	for i := range v {
		value := b.Fields[4+i] + int32(allocation>>(4*i)&7) - 2
		if !guardian {
			value = max(value, 0)
		}
		v[i] = value
		out.Allocation[i] = min(value, limit)
		out.Packed += value << (24 - 6*i)
		total += b.Fields[4+i]
	}
	for _, i := range bonus {
		if i < 0 || i >= 5 {
			return EnemyAttributes{}, false
		}
		v[i]++
	}
	for i, x := range v {
		val := float32(x) * scale
		if val >= 2147483648 || val < -2147483648 {
			out.Attributes[i] = -2147483648
		} else {
			out.Attributes[i] = int32(val)
		}
	}
	if total >= 0 && total < 100 {
		out.Rank = min(5, (104-total)/5)
	}
	return out, true
}

type EnemyLine struct {
	Text             string
	Style16, Style21 int32
}

func (e *Enemies) Lines(id, event int32, condition func(int32, int) int32, messages Messages) []EnemyLine {
	i, ok := e.TalkIndex[id]
	if !ok || condition == nil || messages == nil {
		return nil
	}
	row := e.Talks[i]
	var lines []EnemyLine
	for j := range 5 {
		if row[1+j] == event && condition(row[6+j], j) != -1 {
			lines = append(lines, EnemyLine{messages[row[11+j]], max(0, row[16+j]), max(0, row[21+j])})
		}
	}
	return lines
}
