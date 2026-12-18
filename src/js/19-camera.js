// ======================= CAMERA =======================
function fitView(W, H, box, cover) {
  box = box || MAPDATA.focus;
  const fx = W / ((box[2] - box[0]) * S), fy = H / ((box[3] - box[1]) * S);
  const z = cover ? Math.max(fx, fy) : Math.min(fx, fy);
  VIEW.z = z; VIEW.x = (box[0] + box[2]) / 2 * S - W / 2 / z; VIEW.y = (box[1] + box[3]) / 2 * S - H / 2 / z;
  clampView(W, H);
}
function clampView(W, H) {
  // on the menu the map always covers the screen; in game you may zoom out until the whole map fits
  const menu = typeof inMenu !== 'undefined' && inMenu && !VIEW.hi;
  const minZ = menu ? Math.max(W / (MW * S), H / (MH * S)) : Math.min(W / (MW * S), H / (MH * S)) * 0.9;
  VIEW.z = clamp(VIEW.z, minZ, 14);
  const vw = W / VIEW.z, vh = H / VIEW.z;
  VIEW.x = vw >= MW * S ? (MW * S - vw) / 2 : clamp(VIEW.x, 0, MW * S - vw);
  VIEW.y = vh >= MH * S ? (MH * S - vh) / 2 : clamp(VIEW.y, 0, MH * S - vh);
}
function zoomAt(sx, sy, f, W, H) {
  const [wx, wy] = screenToWorld(sx, sy);
  VIEW.z *= f; clampView(W, H);
  VIEW.x = wx - sx / VIEW.z; VIEW.y = wy - sy / VIEW.z; clampView(W, H);
}

'use strict';
