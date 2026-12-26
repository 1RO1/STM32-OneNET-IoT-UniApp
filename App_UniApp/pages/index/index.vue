<template>
    <view class="page">

        <view class="header">
            <text class="header-title">智能家居控制</text>
            <text class="header-sub">STM32 + ESP8266 + OneNET</text>
        </view>

        <view class="cards">
            <view class="card">
                <text class="card-label">温度</text>
                <view class="card-value-row">
                    <text class="card-value">{{ temp }}</text>
                    <text class="card-unit">℃</text>
                </view>
            </view>
            <view class="card">
                <text class="card-label">湿度</text>
                <view class="card-value-row">
                    <text class="card-value">{{ humi }}</text>
                    <text class="card-unit">%</text>
                </view>
            </view>
        </view>

        <view class="panel">
            <view class="panel-left">
                <text class="panel-title">客厅灯 LED</text>
                <text class="panel-desc">点开关，手机远程控制开发板上的灯</text>
            </view>
            <switch :checked="ledOn" color="#2B6BE4" @change="onLedChange" />
        </view>

        <view class="status">
            <text class="status-text" v-if="lastUpdate">最后更新：{{ lastUpdate }}</text>
            <text class="status-text" v-else>加载中...</text>
            <text class="status-text err" v-if="error">{{ error }}</text>
        </view>

        <view class="tip">
            请确认：手机和开发板都能上网；OneNET 上该设备在线；
            本文件 common/config.js 里填的产品ID/设备名/token 正确。
        </view>

        <view class="footer-wrap">
            <view class="mini-card">
                <image class="mini-img" src="/static/ro.jpg" mode="aspectFit" />
            </view>
        </view>
    </view>
</template>

<script>
import cfg from '@/common/config.js'

function convertValue(raw, type) {
    if (type === 'bool') {
        return raw === true || raw === 1 || raw === '1' || raw === 'true' || raw === 'TRUE'
    }
    const num = Number(raw)
    return isNaN(num) ? raw : num
}

export default {
    data() {
        return {
            temp: '--',
            humi: '--',
            ledOn: false,
            lastUpdate: '',
            error: '',
            timer: null,
            ledIgnoreUntil: 0,
        }
    },

    onLoad() {
        this.refresh()
        this.timer = setInterval(() => this.refresh(), cfg.REFRESH_INTERVAL)
    },

    onUnload() {
        if (this.timer) {
            clearInterval(this.timer)
            this.timer = null
        }
    },

    methods: {

        request(options) {
            return new Promise((resolve, reject) => {
                uni.request({
                    ...options,
                    header: {
                        'Authorization': cfg.AUTH_INFO,
                        'content-type': 'application/json'
                    },
                    success: resolve,
                    fail: reject
                })
            })
        },

        async refresh() {
            try {
                const url = `${cfg.API_BASE_URL}/thingmodel/query-device-property` +
                    `?product_id=${cfg.PRODUCT_ID}&device_name=${cfg.DEVICE_NAME}`
                const res = await this.request({ url, method: 'GET' })
                const body = res.data

                if (body && body.code === 0 && body.data) {
                    const list = body.data
                    list.forEach(item => {
                        if (item.identifier === cfg.ID_TEMPERATURE) {
                            this.temp = convertValue(item.value)
                        } else if (item.identifier === cfg.ID_HUMIDITY) {
                            this.humi = convertValue(item.value)
                        } else if (item.identifier === cfg.ID_LED) {

                            if (Date.now() >= this.ledIgnoreUntil) {
                                this.ledOn = convertValue(item.value, 'bool')
                            }
                        }
                    })
                    const now = new Date()
                    this.lastUpdate = now.toTimeString().slice(0, 8)
                    this.error = ''
                } else {
                    this.error = (body && body.msg) || '查询失败(code=' + (body && body.code) + ')'
                }
            } catch (e) {
                this.error = '网络请求失败，请检查网络/token'
            }
        },

        async onLedChange(e) {
            const newValue = e.detail.value
            this.ledOn = newValue
            uni.showLoading({ title: '设置中...', mask: true })
            try {
                const res = await this.request({
                    url: `${cfg.API_BASE_URL}/thingmodel/set-device-property`,
                    method: 'POST',
                    data: {
                        product_id: cfg.PRODUCT_ID,
                        device_name: cfg.DEVICE_NAME,
                        params: { [cfg.ID_LED]: newValue }
                    }
                })
                uni.hideLoading()
                const body = res.data
                if (body && body.code === 0) {
                    uni.showToast({ title: '设置成功', icon: 'success' })

                    this.ledIgnoreUntil = Date.now() + 1800
                    setTimeout(() => this.refresh(), 1200)
                } else {
                    this.ledIgnoreUntil = 0
                    uni.showToast({ title: (body && body.msg) || '设置失败', icon: 'none' })
                    this.refresh()
                }
            } catch (err) {
                uni.hideLoading()
                this.ledIgnoreUntil = 0
                uni.showToast({ title: '网络错误，设置失败', icon: 'none' })
                this.refresh()
            }
        }
    }
}
</script>

<style>
.page {
    padding: 24rpx;
}

.header {
    padding: 40rpx 8rpx 20rpx;
}
.header-title {
    display: block;
    font-size: 44rpx;
    font-weight: bold;
    color: #1F2937;
}
.header-sub {
    display: block;
    font-size: 24rpx;
    color: #9CA3AF;
    margin-top: 8rpx;
}

.cards {
    display: flex;
    flex-direction: row;
    justify-content: space-between;
}
.card {
    width: 46%;
    background: #ffffff;
    border-radius: 20rpx;
    padding: 30rpx;
    box-shadow: 0 4rpx 16rpx rgba(31, 41, 55, 0.06);
}
.card-label {
    font-size: 26rpx;
    color: #6B7280;
}
.card-value-row {
    display: flex;
    align-items: baseline;
    margin-top: 12rpx;
}
.card-value {
    font-size: 72rpx;
    font-weight: bold;
    color: #1F2937;
}
.card-unit {
    font-size: 28rpx;
    color: #6B7280;
    margin-left: 6rpx;
}

.panel {
    margin-top: 24rpx;
    background: #ffffff;
    border-radius: 20rpx;
    padding: 30rpx;
    display: flex;
    align-items: center;
    justify-content: space-between;
    box-shadow: 0 4rpx 16rpx rgba(31, 41, 55, 0.06);
}
.panel-title {
    font-size: 30rpx;
    font-weight: bold;
    color: #1F2937;
}
.panel-desc {
    display: block;
    font-size: 22rpx;
    color: #9CA3AF;
    margin-top: 8rpx;
}

.status {
    margin-top: 24rpx;
}
.status-text {
    font-size: 24rpx;
    color: #6B7280;
}
.status-text.err {
    color: #DC2626;
}

.tip {
    margin-top: 24rpx;
    font-size: 22rpx;
    color: #9CA3AF;
    line-height: 1.6;
}

/* 底部小卡片：居中偏下 */
.footer-wrap {
    display: flex;
    justify-content: center;
    margin-top: 48rpx;
}
.mini-card {
    width: 220rpx;
    height: 220rpx;
    background: #ffffff;
    border-radius: 28rpx;
    box-shadow: 0 6rpx 20rpx rgba(31, 41, 55, 0.08);
    display: flex;
    align-items: center;
    justify-content: center;
    overflow: hidden;
}
.mini-img {
    width: 180rpx;
    height: 180rpx;   /* 图片等比缩放居中，不变形 */
}
</style>
