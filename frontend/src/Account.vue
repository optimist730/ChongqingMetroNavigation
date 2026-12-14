<script setup lang="ts">
import { ref } from 'vue'
import { api, session, type Session } from './api'
import Icon from './Icon.vue'

const emit = defineEmits<{ logout: [] }>()
const popup = ref<HTMLDialogElement>()
const register = ref(false)
const name = ref('')
const secret = ref('')
const busy = ref(false)
const error = ref('')

function show() {
  register.value = false
  error.value = ''
  secret.value = ''
  popup.value?.showModal()
}
defineExpose({ show })
async function submit() {
  busy.value = true
  error.value = ''
  const logout = !!session.value.user
  try {
    session.value = await api<Session>('/api/auth/' + (logout ? 'logout' : register.value ? 'register' : 'login'),
      logout ? {} : { username: name.value, password: secret.value })
    if (logout) emit('logout')
    popup.value?.close()
  } catch (e) { error.value = (e as Error).message }
  finally { busy.value = false; secret.value = '' }
}
</script>

<template>
  <button class="profile-button" @click="show" :title="session.user?.username ?? '登录或注册'">
    <Icon name="user" :size="17" /><span>{{ session.user?.username ?? '登录' }}</span>
  </button>
  <dialog ref="popup" class="login-box">
    <form @submit.prevent="submit">
      <div class="section-title">
        <img src="/metro.svg" width="42" height="42" alt="" />
        <button class="icon-button" type="button" @click="popup?.close()" aria-label="关闭"><Icon name="close" /></button>
      </div>
      <template v-if="session.user">
        <h2>{{ session.user.username }}</h2>
        <p>{{ session.user.role === 'ADMIN' ? '路网管理员' : '乘客账号' }}</p>
      </template>
      <template v-else>
        <h2>{{ register ? '创建乘客账号' : '登录山城轨道' }}</h2>
        <p>登录后可保存常用路线，查看历史行程。</p>
        <label class="form-field">账号<input required v-model.trim="name" autocomplete="username" maxlength="64" placeholder="请输入账号" /></label>
        <label class="form-field">密码<input required v-model="secret" type="password" :autocomplete="register ? 'new-password' : 'current-password'" minlength="8" placeholder="至少 8 个字符" /></label>
      </template>
      <p v-if="error" class="notice error" role="alert">{{ error }}</p>
      <button class="primary" :disabled="busy">{{ session.user ? '退出登录' : register ? '注册并登录' : '登录' }}</button>
      <button class="link-button" type="button" v-if="!session.user" @click="register = !register; error = ''">
        {{ register ? '已有账号，返回登录' : '首次使用？注册乘客账号' }}
      </button>
    </form>
  </dialog>
</template>

<style scoped>
.profile-button { display: flex; align-items: center; gap: 6px; color: var(--green); font-weight: 600; background: var(--wash); padding: 10px 13px; border-radius: 12px; }
.profile-button span { overflow: hidden; text-overflow: ellipsis; max-width: 78px; white-space: nowrap; }
.login-box { margin: auto; width: min(370px,94vw); border: 0; border-radius: 22px; padding: 28px; color: var(--ink); }
.login-box::backdrop { background: #102e3466; backdrop-filter: blur(3px); }
h2 { margin: 18px 0 8px; overflow-wrap: anywhere; }
p { color: var(--muted); margin-bottom: 15px; font-size: 13px; }
input { height: 43px; }
.primary { width: 100%; margin: 20px 0 9px; }
@media(max-width:1060px){.profile-button span {max-width:45px}.profile-button{padding:9px}}
@media(max-width:900px) and (min-width:801px), (max-width:380px){.profile-button span{display:none}}
</style>
