import { describe, expect, it } from 'vitest';
import { densityFor } from './density';

describe('adaptive density', () => {
  it('picks compact for small windows and plugin editors', () => {
    expect(densityFor(960, 600)).toBe('compact');
    expect(densityFor(1024, 768)).toBe('compact');
    expect(densityFor(1366, 690)).toBe('compact');
  });
  it('standard on conventional desktops', () => {
    expect(densityFor(1280, 720)).toBe('standard');
    expect(densityFor(1440, 900)).toBe('standard');
    expect(densityFor(1920, 980)).toBe('standard');
  });
  it('expanded on large screens', () => {
    expect(densityFor(1920, 1080)).toBe('expanded');
    expect(densityFor(2560, 1440)).toBe('expanded');
    expect(densityFor(3440, 1440)).toBe('expanded');
  });
});
