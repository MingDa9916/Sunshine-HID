<script setup>
import {computed} from 'vue'
import {parseBooleanSetting} from '../../boolean.js'
import {validVbr} from '../../vbr.js'
import Checkbox from '../../../Checkbox.vue'
const props = defineProps({config: {type: Object, required: true}})
const enabled = key => parseBooleanSetting(props.config[key])?.enabled ?? true
const samples = [
  ['1280 × 720', 60, 2000, 4000],
  ['1920 × 1080', 60, 4000, 6000],
  ['2772 × 1280', 60, 6800, 9600],
  ['2560 × 1440', 60, 7000, 10000],
  ['2560 × 1440', 120, 7000, 10000],
  ['3840 × 2160', 60, 15000, 22000],
]
// Mirror the encoder's reference points. The client can negotiate a smaller video budget.
const preview = computed(() => {
  const c = props.config
  if (!validVbr(c)) return []
  return samples.map(([mode, fps, t, p]) => {
    const weight = c.vt_vbr_quality === 'saver' ? 0.75 : c.vt_vbr_quality === 'quality' ? 1.3 : 1
    const scale = weight * (enabled('vt_vbr_auto_fps') ? Math.sqrt(fps / 60) : 1)
    const auto = enabled('vt_vbr_auto_resolution')
    const target = c.vt_vbr_target * scale * (auto ? t / 7000 : 1)
    const peak = c.vt_vbr_peak * scale * (auto ? p / 10000 : 1)
    const cap = Math.min(500000, Math.max(100, Math.round(peak)), +c.max_bitrate > 0 ? +c.max_bitrate : 500000)
    const adjusted = Math.max(1, Math.round(Math.min(1, target / peak) * cap))
    return {mode, fps, target: adjusted / 1000, peak: cap / 1000}
  })
})
</script>
<template>
  <section class="card mb-4" aria-labelledby="vbr-heading">
    <div class="card-body">
      <div class="d-flex flex-wrap justify-content-between align-items-center gap-2">
        <h2 class="h5 mb-0" id="vbr-heading">{{ $t('config.vbr_title') }}</h2>
        <Checkbox id="vt_vbr_enabled" class="form-switch" locale-prefix="config" desc="" v-model="config.vt_vbr_enabled" />
      </div>
      <p class="form-text mb-3">{{ $t('config.vbr_help') }}</p>
      <fieldset :disabled="!enabled('vt_vbr_enabled')">
        <div class="d-flex gap-3 flex-wrap mb-3">
          <Checkbox v-for="key in ['vt_vbr_auto_resolution','vt_vbr_auto_fps']" :key="key"
                    :id="key" class="form-switch" locale-prefix="config" desc="" v-model="config[key]" />
        </div>
        <div class="row g-3">
          <div class="col-12 col-sm-6 mb-3">
            <label class="form-label" for="vt_vbr_quality">{{ $t('config.vt_vbr_quality') }}</label>
            <select class="form-select" id="vt_vbr_quality" v-model="config.vt_vbr_quality">
              <option v-for="q in ['saver','balanced','quality']" :key="q" :value="q">{{ $t('config.vbr_' + q) }}</option>
            </select>
          </div>
          <div class="col-12 col-sm-6 mb-3" v-for="key in ['vt_vbr_buffer','vt_vbr_target','vt_vbr_peak']" :key="key">
            <label :for="key" class="form-label">{{ $t('config.' + key) }}</label>
            <div class="input-group">
              <input class="form-control" :id="key" type="number" required v-model.number="config[key]"
                     :min="key === 'vt_vbr_buffer' ? 0.1 : 100" :max="key === 'vt_vbr_buffer' ? 5 : 500000"
                     :step="key === 'vt_vbr_buffer' ? 'any' : 1" />
              <span class="input-group-text">{{ key === 'vt_vbr_buffer' ? 's' : 'Kbps' }}</span>
            </div>
          </div>
        </div>
      </fieldset>
      <details v-if="enabled('vt_vbr_enabled') && preview.length">
        <summary class="text-primary">{{ $t('config.vbr_preview') }}</summary>
        <div class="table-responsive mt-2">
          <table class="table table-sm align-middle mb-1">
            <thead><tr><th>{{ $t('config.vbr_mode') }}</th><th>FPS</th><th>{{ $t('config.vt_vbr_target') }}</th><th>{{ $t('config.vt_vbr_peak') }}</th></tr></thead>
            <tbody><tr v-for="r in preview" :key="r.mode + r.fps"><td>{{ r.mode }}</td><td>{{ r.fps }}</td><td>{{ r.target }}</td><td>{{ r.peak }}</td></tr></tbody>
          </table>
        </div>
        <p class="form-text mb-0">{{ $t('config.vbr_note') }}</p>
      </details>
    </div>
  </section>
</template>
