#include <zephyr/kernel.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/mgmt/mcumgr/transport/smp_bt.h>
#include <zephyr/dfu/mcuboot.h>
#include <zephyr/sys/reboot.h>

static const struct bt_data adv[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
    BT_DATA_BYTES(BT_DATA_UUID128_ALL, SMP_BT_SVC_UUID_VAL)
};
static const struct bt_data scan[] = {
    BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME, sizeof(CONFIG_BT_DEVICE_NAME) - 1)
};

static int advertise(void)
{
    return bt_le_adv_start(BT_LE_ADV_CONN_FAST_1, adv, ARRAY_SIZE(adv),
                           scan, ARRAY_SIZE(scan));
}

static void resume_adv(struct k_work *work)
{
    int rc = advertise();
    if (rc) printk("Error al reanudar BLE=%d\n", rc);
}
K_WORK_DEFINE(restart_adv, resume_adv);
static void recycled(void) { k_work_submit(&restart_adv); }
BT_CONN_CB_DEFINE(callbacks) = { .recycled = recycled };

int main(void)
{
    printk("ANIOT %s\n", CONFIG_MCUBOOT_IMGTOOL_SIGN_VERSION);
    int rc = bt_enable(NULL);
    if (!rc) rc = advertise();
    bool trial = !boot_is_img_confirmed();
    if (trial && IS_ENABLED(CONFIG_ANIOT_FAIL_TRIAL)) rc = -EIO;
    if (rc) {
        printk("Fallo de autodiagnóstico=%d, prueba=%d\n", rc, trial);
        k_sleep(K_SECONDS(2));
        if (trial) sys_reboot(SYS_REBOOT_COLD);
        return 1;
    }
    if (trial && boot_write_img_confirmed()) {
        printk("Error al confirmar\n");
        k_sleep(K_SECONDS(2));
        sys_reboot(SYS_REBOOT_COLD);
    }
    printk("ANIOT-OTA disponible por BLE\n");
    return 0;
}
