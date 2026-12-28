/** @brief Validate the reference budget before sending the full configuration to Sunshine. */
export function validVbr(c) {
  if (!c || c.vt_vbr_target === undefined) return true
  const target = Number(c.vt_vbr_target), peak = Number(c.vt_vbr_peak), buffer = Number(c.vt_vbr_buffer)
  return Number.isInteger(target) && Number.isInteger(peak) &&
    target >= 100 && peak <= 500000 && target <= peak && buffer >= 0.1 && buffer <= 5
}
