package protocol

type Batch struct{ motions, removals []byte }

func addRecord(buf *[]byte, text string) bool {
	if text == "" || len(text) >= 4096-len(*buf) {
		return false
	}
	*buf = append(*buf, text...)
	*buf = append(*buf, ',')
	return true
}
func (b *Batch) Motion(record string) bool { return addRecord(&b.motions, record) }
func (b *Batch) Remove(number int32) bool {
	return number >= 0 && addRecord(&b.removals, Number(number))
}
func (b *Batch) Flush(send func([]byte) bool) bool {
	if len(b.motions)+len(b.removals) == 0 {
		return true
	}
	var out []byte
	for i, p := range [][]byte{b.motions, b.removals} {
		if len(p) > 0 {
			out = append(out, []string{"NI ", "uSB "}[i]...)
			out = append(out, Escape(string(p[:len(p)-1]))...)
			out = append(out, ' ', '\n')
		}
	}
	if !send(out) {
		return false
	}
	*b = Batch{}
	return true
}
