package game

import "math"

func damageInt(n float64) int32 {
	if !(n >= math.MinInt32 && n < 2147483648) {
		return math.MinInt32
	}
	return int32(n)
}

func (b *BattleRuntime) treatment(a damageActor, rows [][20]int32, field int) (int32, bool) {
	if field < 0 || field >= 20 {
		return 0, false
	}
	if a.typeState == 0 || a.treatment < 1 || int(a.treatment) > len(rows) {
		return 100, true
	}
	row := &rows[a.treatment-1]
	field &^= 1
	spread := row[field+1]
	n, ok := b.draw(100-spread, 100+spread)
	if !ok {
		return 0, false
	}
	product := row[field] * n
	if product < 50 {
		return 1, true
	}
	return int32((uint32(product) + 50) / 100), true
}

func (b *BattleRuntime) damageElements(a damageActor, rows [][20]int32) ([4]float32, bool) {
	var values [4]float32
	rate, ok := b.treatment(a, rows, 18)
	if !ok {
		return values, false
	}
	offset := 0
	if a.reverse > 0 {
		offset = 2
	}
	for i := range values {
		value := float32(a.elements[(offset+i)&3])
		if a.typeState != 0 && int32(i) == a.treatedElement {
			value = float32(rate) * value / 100
		}
		values[i] = max(0, value)
	}
	return values, true
}

func limitElements(values *[4]float32, limit int32) float32 {
	sum := values[0] + values[1] + values[2] + values[3]
	if limit > 40 && float32(limit) < sum {
		factor := float32(limit) / sum
		for i := range values {
			values[i] *= factor
		}
		sum = values[0] + values[1] + values[2] + values[3]
	}
	return sum
}

func elementRate(a, d [4]float32, rate, limit int32) int32 {
	at, dt := limitElements(&a, limit), limitElements(&d, limit)
	factor := float64(rate) * 0.01
	var weighted [4]float32
	for i, v := range d {
		weighted[i] = float32(float64(v) * factor)
	}
	var result float64
	for i, v := range a {
		cross := weighted[(i+1)&3] - weighted[(i+3)&3]
		result += float64(v) * 0.01 * float64(cross)
	}
	return damageInt(result + float64(at)*0.01*float64(rate) - float64(dt)*0.01*float64(rate))
}

func fieldDamage(d [4]float32, element uint32, rate, damage int32) int32 {
	for i, v := range d {
		if element == 1<<i {
			return damageInt(float64(damage) - float64(v)*(float64(rate)*0.01)*(float64(damage)*0.01))
		}
	}
	return damage
}
