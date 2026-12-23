// The extra stonework and metalwork use the same indexed patch layout as the
// first game's Course. Tessellation happens once here, never during a wave.
export function surface(T, material) {
  const positions = [], uvs = [], paint = [], indices = [];
  function grid(tone, m, n, shape, sx = 1, sy = 1) {
    const tint = new T.Color(tone[0]), first = positions.length / 3;
    for (let j = 0; j <= n; j++) for (let i = 0; i <= m; i++) {
      const u = i / m, v = j / n;
      positions.push(...shape(u, v));
      uvs.push(u * sx, v * sy);
      paint.push(tint.r, tint.g, tint.b, tone[1]);
      if (i < m && j < n) {
        const a = first + j * (m + 1) + i, b = a + m + 1;
        indices.push(a, a + 1, b, b, a + 1, b + 1);
      }
    }
  }
  function mesh(name) {
    const g = new T.BufferGeometry();
    g.setAttribute('position', new T.Float32BufferAttribute(positions,3));
    g.setAttribute('uv', new T.Float32BufferAttribute(uvs,2));
    g.setAttribute('finish', new T.Float32BufferAttribute(paint,4));
    g.setIndex(indices);
    g.computeVertexNormals();
    const result = new T.Mesh(g,material);
    result.name = name;
    return result;
  }
  return {grid, mesh, positions};
}
