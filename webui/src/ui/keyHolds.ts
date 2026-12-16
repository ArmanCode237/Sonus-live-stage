// v40 virtual keyboard: pointer → key bookkeeping. A key sounds while at least one pointer
// (mouse, pen, finger) holds it; sliding a pointer to another key releases the previous one.

export class KeyHolds {
  private byPointer = new Map<number, number>();
  private count = new Map<number, number>();
  constructor(private send: (note: number, on: boolean) => void) {}
  down(pointer: number, note: number): void {
    if (this.byPointer.get(pointer) === note) return;
    this.up(pointer);
    this.byPointer.set(pointer, note);
    const n = (this.count.get(note) ?? 0) + 1;
    this.count.set(note, n);
    if (n === 1) this.send(note, true);
  }
  up(pointer: number, note?: number): void {
    const held = this.byPointer.get(pointer);
    if (held === undefined || (note !== undefined && held !== note)) return;
    this.byPointer.delete(pointer);
    const n = (this.count.get(held) ?? 1) - 1;
    if (n > 0) { this.count.set(held, n); return; }
    this.count.delete(held);
    this.send(held, false);
  }
  releaseAll(): void { for (const pointer of [...this.byPointer.keys()]) this.up(pointer); }
  get size(): number { return this.count.size; }
}
