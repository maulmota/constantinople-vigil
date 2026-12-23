// Preserve shoes and remove the replaced upper accessories.
export function discard(name,x,y,z) { return name === "Cobbler" && y > 0.37; }
