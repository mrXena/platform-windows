/**
 * @copyright (c) 2026, MacRsh
 *
 * @license SPDX-License-Identifier: Apache-2.0
 */

#include <mrX/tests/mr_test.h>
#if defined(MR_USE_TEST) && defined(MR_USE_WIN)
#include <mrX/platform/mr_platform.h>
#include <mrX/libc/mr_string.h>
#include <setjmp.h>
#include <stdio.h>

#if defined(MR_USE_DRIVER_GPIO)
/* GPIO interrupt test state */
static volatile int win_test_gpio_irq_count;
static volatile mr_uint32_t win_test_gpio_irq_pin;

static void win_test_gpio_irq_cb(mr_waiter_t *waiter, void *param,
                                 mr_wait_event_t events, const void *data) {
    const mr_gpio_event_data_t *ev;

    MR_IGNORE(waiter);
    MR_IGNORE(param);
    ev = (const mr_gpio_event_data_t *)data;
    if ((events & MR_GPIO_WAIT_EXTI) && ev) {
        win_test_gpio_irq_count++;
        win_test_gpio_irq_pin = ev->pin;
    }
}

MR_TEST(win_sim, gpio_io_and_exti) {
    mr_driver_t drv;
    mr_sim_gpio_t sim;
    mr_gpio_config_t config = {0};
    mr_waiter_t waiter;
    mr_uint8_t value = 0;
    mr_uint32_t port_value = 0;
    mr_err_t ret;

    /* Init GPIO driver */
    ret = mr_sim_gpio_init(&drv, &sim, 0x0000FFFFU, (1U << 1));
    MR_TEST_ASSERT_EQ_INT(ret, 0);

    /* Check output pin */
    ret = mr_gpio_output(&drv, 0, MR_GPIO_OTYPE_PP, MR_GPIO_LEVEL_HIGH);
    MR_TEST_ASSERT_EQ_INT(ret, 0);
    MR_TEST_EXPECT_EQ_INT(mr_sim_gpio_get(&drv, 0, &value), 0);
    MR_TEST_EXPECT_EQ_UINT(value, 1U);

    /* Check inverted pin: logical HIGH -> physical LOW */
    ret = mr_gpio_output(&drv, 1, MR_GPIO_OTYPE_PP, MR_GPIO_LEVEL_HIGH);
    MR_TEST_ASSERT_EQ_INT(ret, 0);
    MR_TEST_EXPECT_EQ_INT(mr_sim_gpio_get(&drv, 1, &value), 0);
    MR_TEST_EXPECT_EQ_UINT(value, 0U);
    MR_TEST_EXPECT_EQ_INT((int)mr_gpio_read(&drv, 1, &value), 1);
    MR_TEST_EXPECT_EQ_UINT(value, 1U);

    /* Check input pin */
    ret = mr_gpio_input(&drv, 2, MR_GPIO_PULL_NONE);
    MR_TEST_ASSERT_EQ_INT(ret, 0);
    MR_TEST_EXPECT_EQ_INT(mr_sim_gpio_set(&drv, 2, 1U), 0);
    MR_TEST_EXPECT_EQ_INT((int)mr_gpio_read(&drv, 2, &value), 1);
    MR_TEST_EXPECT_EQ_UINT(value, 1U);
    MR_TEST_EXPECT_EQ_INT((int)mr_gpio_port_read(&drv, &port_value), 4);
    MR_TEST_EXPECT_EQ_UINT(port_value & 0x7U, 0x7U);

    /* Check rising edge EXTI on pin 3 */
    win_test_gpio_irq_count = 0;
    win_test_gpio_irq_pin = 0xFFFFFFFFU;
    config.mode = MR_GPIO_MODE_IRQ_RISING;
    config.pull = MR_GPIO_PULL_NONE;
    ret = mr_gpio_configure(&drv, 3, &config);
    MR_TEST_ASSERT_EQ_INT(ret, 0);
    ret = mr_waiter_init(&waiter, win_test_gpio_irq_cb, MR_NULL,
                         MR_GPIO_WAIT_EXTI);
    MR_TEST_ASSERT_EQ_INT(ret, 0);
    MR_TEST_ASSERT_EQ_INT(mr_gpio_event_attach(&drv, 3, &waiter), 0);
    MR_TEST_ASSERT_EQ_INT(mr_gpio_event_enable(&drv, 3, MR_GPIO_WAIT_EXTI), 0);
    MR_TEST_EXPECT_EQ_INT(mr_sim_gpio_set(&drv, 3, 0U), 0);
    MR_TEST_EXPECT_EQ_INT(win_test_gpio_irq_count, 0);
    MR_TEST_EXPECT_EQ_INT(mr_sim_gpio_set(&drv, 3, 1U), 0);
    MR_TEST_EXPECT_EQ_INT(win_test_gpio_irq_count, 1);
    MR_TEST_EXPECT_EQ_UINT(win_test_gpio_irq_pin, 3U);

    /* Check out-of-range pin */
    MR_TEST_EXPECT_EQ_INT(mr_sim_gpio_set(&drv, 16, 1U), -MR_EINVAL);

    /* Delete GPIO driver */
    mr_waiter_del(&waiter);
    mr_driver_shutdown(&drv);
    mr_gpio_del(&drv);
}
#endif /* defined(MR_USE_DRIVER_GPIO) */

#if defined(MR_USE_DRIVER_ADC)
/* ADC event test state */
static volatile mr_uint32_t win_test_adc_events;

static void win_test_adc_ev_cb(mr_waiter_t *waiter, void *param,
                               mr_wait_event_t events, const void *data) {
    MR_IGNORE(waiter);
    MR_IGNORE(param);
    MR_IGNORE(data);
    win_test_adc_events |= (mr_uint32_t)events;
}

MR_TEST(win_sim, adc_sample_and_stream) {
    mr_driver_t drv;
    mr_sim_adc_t sim;
    mr_adc_config_t config = {
        .diff = MR_ADC_DIFF_SINGLE,
        .ref = MR_ADC_REF_INTERNAL,
        .gain = MR_ADC_GAIN_1,
    };
    mr_uint16_t samples[4] = {0};
    mr_adc_seq_t seq = {
        .channels = (1U << 0) | (1U << 2),
        .resolution = 12U,
        .oversample = 0U,
        .size = sizeof(samples),
        .buf = samples,
    };
    mr_uint32_t raw = 0U;
    mr_err_t ret;

    /* Init ADC driver */
    ret = mr_sim_adc_init(&drv, &sim, 3300U, 0x000000FFU);
    MR_TEST_ASSERT_EQ_INT(ret, 0);
    MR_TEST_ASSERT_EQ_INT(mr_adc_configure(&drv, 0, &config), 0);
    MR_TEST_ASSERT_EQ_INT(mr_adc_configure(&drv, 2, &config), 0);

    /* Check raw and millivolt input values */
    MR_TEST_ASSERT_EQ_INT(mr_sim_adc_set(&drv, 0, 1234U), 0);
    MR_TEST_ASSERT_EQ_INT(mr_sim_adc_set_millivolt(&drv, 2, 1650, 12U), 0);
    MR_TEST_EXPECT_EQ_INT(mr_sim_adc_get(&drv, 2, &raw), 0);
    MR_TEST_EXPECT_EQ_UINT(raw, 2048U);

    /* Check sequence conversion */
    MR_TEST_EXPECT_EQ_INT((int)mr_adc_read(&drv, &seq), (int)sizeof(samples));
    MR_TEST_EXPECT_EQ_UINT(samples[0], 1234U);
    MR_TEST_EXPECT_EQ_UINT(samples[1], 2048U);
    MR_TEST_EXPECT_EQ_UINT(samples[2], 1234U);
    MR_TEST_EXPECT_EQ_UINT(samples[3], 2048U);

#if defined(MR_USE_DRIVER_ADC_STREAM)
    {
        mr_adc_stream_config_t stream_config = {
            .source = MR_ADC_STREAM_SOURCE_SOFTWARE,
            .circular = MR_FALSE,
        };
        mr_waiter_t waiter;
        mr_bool_t busy = MR_FALSE;

        /* Check stream half and full events */
        win_test_adc_events = 0U;
        MR_TEST_ASSERT_EQ_INT(
            mr_waiter_init(&waiter, win_test_adc_ev_cb, MR_NULL,
                           MR_ADC_WAIT_STREAM_HALF | MR_ADC_WAIT_STREAM_FULL),
            0);
        MR_TEST_ASSERT_EQ_INT(mr_adc_event_attach(&drv, &waiter), 0);
        MR_TEST_ASSERT_EQ_INT(
            mr_adc_event_enable(&drv, MR_ADC_WAIT_STREAM_HALF
                                          | MR_ADC_WAIT_STREAM_FULL),
            0);
        MR_TEST_ASSERT_EQ_INT(mr_adc_stream_start(&drv, &seq, &stream_config),
                              0);
        MR_TEST_ASSERT_EQ_INT(mr_sim_adc_stream_step(&drv), 0);
        MR_TEST_EXPECT_EQ_UINT(win_test_adc_events, MR_ADC_WAIT_STREAM_HALF);
        MR_TEST_ASSERT_EQ_INT(mr_sim_adc_stream_step(&drv), 0);
        MR_TEST_EXPECT_EQ_UINT(win_test_adc_events,
                               MR_ADC_WAIT_STREAM_HALF
                                   | MR_ADC_WAIT_STREAM_FULL);
        MR_TEST_ASSERT_EQ_INT(mr_adc_stream_is_busy(&drv, &busy), 0);
        MR_TEST_EXPECT_EQ_INT(busy, MR_FALSE);
        mr_waiter_del(&waiter);
    }
#endif /* defined(MR_USE_DRIVER_ADC_STREAM) */

    /* Delete ADC driver */
    mr_driver_shutdown(&drv);
    mr_adc_del(&drv);
}
#endif /* defined(MR_USE_DRIVER_ADC) */

#if defined(MR_USE_DRIVER_FLASH)
static jmp_buf win_test_flash_jmp;

static void win_test_flash_pl_cb(mr_driver_t *drv, void *user_data) {
    MR_IGNORE(drv);
    MR_IGNORE(user_data);
    longjmp(win_test_flash_jmp, 1);
}

MR_TEST(win_sim, flash_nor_and_power_loss) {
    const char *path = "ci_test_win_flash.bin";
    mr_driver_t drv;
    mr_sim_flash_t sim;
    mr_sim_flash_config_t config = {
        .path = path,
        .size = 16384U,
        .erase_size = 4096U,
        .program_size = 4U,
        .page_size = 256U,
        .erased_byte = 0xFFU,
        .strict = MR_TRUE,
    };
    mr_uint8_t wbuf[8] = {0xAA, 0x55, 0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC};
    mr_uint8_t rbuf[8] = {0};
    mr_uint8_t illegal[4] = {0xFF, 0xFF, 0xFF, 0xFF};
    mr_err_t ret;

    /* Init flash simulator */
    remove(path);
    ret = mr_sim_flash_init(&drv, &sim, &config);
    MR_TEST_ASSERT_EQ_INT(ret, 0);

    /* Check erased flash reads */
    MR_TEST_ASSERT_EQ_INT((int)mr_flash_read(&drv, 0U, rbuf, sizeof(rbuf)), 8);
    MR_TEST_EXPECT_EQ_UINT(rbuf[0], 0xFFU);
    MR_TEST_EXPECT_EQ_UINT(rbuf[7], 0xFFU);

    /* Check unaligned program and erase ranges are rejected */
    MR_TEST_EXPECT_EQ_INT((int)mr_flash_program(&drv, 1U, wbuf, 4U),
                          -MR_EINVAL);
    MR_TEST_EXPECT_EQ_INT(mr_flash_erase(&drv, 1024U, 4096U), -MR_EINVAL);

    /* Check program and read back */
    MR_TEST_ASSERT_EQ_INT((int)mr_flash_program(&drv, 0U, wbuf, sizeof(wbuf)),
                          8);
    MR_TEST_ASSERT_EQ_INT((int)mr_flash_read(&drv, 0U, rbuf, sizeof(rbuf)), 8);
    MR_TEST_EXPECT_EQ_INT(mr_memcmp(wbuf, rbuf, sizeof(wbuf)), 0);

    /* Check programming a non-erased page fails */
    MR_TEST_EXPECT_EQ_INT((int)mr_flash_program(&drv, 0U, illegal, 4U),
                          -MR_EIO);

    /* Check erase */
    MR_TEST_ASSERT_EQ_INT(mr_flash_erase(&drv, 0U, 4096U), 0);
    MR_TEST_ASSERT_EQ_INT((int)mr_flash_read(&drv, 0U, rbuf, sizeof(rbuf)), 8);
    MR_TEST_EXPECT_EQ_UINT(rbuf[0], 0xFFU);

    /* Check power-loss injection with a partial write */
    MR_TEST_ASSERT_EQ_INT(mr_sim_flash_power_loss_arm(
                              &drv, 0U, 4U, win_test_flash_pl_cb, MR_NULL),
                          0);
    if (setjmp(win_test_flash_jmp) == 0) {
        (void)mr_flash_program(&drv, 0U, wbuf, sizeof(wbuf));
        MR_TEST_EXPECT_EQ_INT(1, 0);
    }
    MR_TEST_EXPECT_EQ_INT(mr_sim_flash_power_loss_triggered(&drv), MR_TRUE);

    /* Re-open the file and check the torn write persisted */
    MR_TEST_ASSERT_EQ_INT(mr_sim_flash_deinit(&drv), 0);
    MR_TEST_ASSERT_EQ_INT(mr_sim_flash_init(&drv, &sim, &config), 0);
    MR_TEST_ASSERT_EQ_INT((int)mr_flash_read(&drv, 0U, rbuf, sizeof(rbuf)), 8);
    MR_TEST_EXPECT_EQ_INT(mr_memcmp(rbuf, wbuf, 4U), 0);
    MR_TEST_EXPECT_EQ_UINT(rbuf[4], 0xFFU);
    MR_TEST_EXPECT_EQ_UINT(rbuf[7], 0xFFU);

    /* Delete flash simulator */
    MR_TEST_ASSERT_EQ_INT(mr_sim_flash_deinit(&drv), 0);
    remove(path);
}
#endif /* defined(MR_USE_DRIVER_FLASH) */

#if defined(MR_USE_DRIVER_UART)
#if defined(MR_USE_WIN_UART_TCP)
static mr_bool_t win_test_uart_tcp_exchange(mr_driver_t *drv,
                                            mr_uint16_t port) {
    SOCKET cli = INVALID_SOCKET;
    struct sockaddr_in address;
    DWORD timeout = 3000U;
    DWORD start;
    char buf[4];
    int total, received;
    mr_bool_t ok = MR_FALSE;

    /* Connect to the simulated UART TCP server */
    if (port == 0U) {
        return MR_FALSE;
    }
    cli = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (cli == INVALID_SOCKET) {
        return MR_FALSE;
    }
    if (setsockopt(cli, SOL_SOCKET, SO_RCVTIMEO, (const char *)&timeout,
                   sizeof(timeout))
            == SOCKET_ERROR
        || setsockopt(cli, SOL_SOCKET, SO_SNDTIMEO, (const char *)&timeout,
                      sizeof(timeout))
               == SOCKET_ERROR) {
        goto cleanup;
    }
    mr_memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    if (inet_pton(AF_INET, "127.0.0.1", &address.sin_addr) != 1
        || connect(cli, (struct sockaddr *)&address, sizeof(address)) != 0) {
        goto cleanup;
    }

    /* Wait for the simulated UART connection */
    start = GetTickCount();
    while (!mr_sim_uart_tcp_connected(drv)) {
        if ((GetTickCount() - start) >= timeout) {
            goto cleanup;
        }
        Sleep(10);
    }

    /* TCP may send and receive any positive prefix of a byte stream */
    for (total = 0; total < (int)sizeof(buf); total += received) {
        received = send(cli, "ping" + total, (int)sizeof(buf) - total, 0);
        if (received <= 0) {
            goto cleanup;
        }
    }

    /* Read the full request from the simulated UART */
    start = GetTickCount();
    total = 0;
    while (total < (int)sizeof(buf)) {
        mr_ssize_t got
            = mr_uart_read(drv, buf + total, sizeof(buf) - (mr_size_t)total);

        if (got < 0 || got > (mr_ssize_t)(sizeof(buf) - (mr_size_t)total)) {
            goto cleanup;
        }
        total += (int)got;
        if (total < (int)sizeof(buf)) {
            if ((GetTickCount() - start) >= timeout) {
                goto cleanup;
            }
            Sleep(10);
        }
    }

    /* Check request and send response */
    if (mr_memcmp(buf, "ping", sizeof(buf)) != 0
        || mr_uart_write(drv, "pong", sizeof(buf)) != (mr_ssize_t)sizeof(buf)) {
        goto cleanup;
    }

    /* Read the full response */
    for (total = 0; total < (int)sizeof(buf); total += received) {
        received = recv(cli, buf + total, (int)sizeof(buf) - total, 0);
        if (received <= 0) {
            goto cleanup;
        }
    }
    ok = mr_memcmp(buf, "pong", sizeof(buf)) == 0 ? MR_TRUE : MR_FALSE;

cleanup:
    /* Close the client socket */
    closesocket(cli);
    return ok;
}
#endif /* defined(MR_USE_WIN_UART_TCP) */

MR_TEST(win_sim, uart_mem_and_tcp) {
    mr_driver_t drv;
    mr_sim_uart_t sim;
    mr_sim_uart_config_t mem_config = {
        .mode = MR_SIM_UART_MODE_MEM,
    };
    char buf[32] = {0};

    /* Check memory backend */
    MR_TEST_ASSERT_EQ_INT(mr_sim_uart_init(&drv, &sim, &mem_config), 0);
    MR_TEST_ASSERT_EQ_INT((int)mr_uart_write(&drv, "hello", 5U), 5);
    MR_TEST_EXPECT_EQ_INT((int)mr_sim_uart_tx_pop(&drv, buf, sizeof(buf)), 5);
    MR_TEST_EXPECT_EQ_INT(mr_memcmp(buf, "hello", 5U), 0);
    MR_TEST_ASSERT_EQ_INT((int)mr_sim_uart_rx_push(&drv, "world", 5U), 5);
    MR_TEST_EXPECT_EQ_INT((int)mr_uart_read(&drv, buf, sizeof(buf)), 5);
    MR_TEST_EXPECT_EQ_INT(mr_memcmp(buf, "world", 5U), 0);
    MR_TEST_ASSERT_EQ_INT(mr_sim_uart_deinit(&drv), 0);

#if defined(MR_USE_WIN_UART_TCP)
    {
        mr_sim_uart_config_t tcp_config = {
            .mode = MR_SIM_UART_MODE_TCP,
            .host = "127.0.0.1",
            .port = 0U,
        };
        mr_bool_t ok;

        /* Check TCP backend */
        MR_TEST_ASSERT_EQ_INT(mr_sim_uart_init(&drv, &sim, &tcp_config), 0);
        ok = win_test_uart_tcp_exchange(&drv, mr_sim_uart_tcp_port(&drv));

        /* Stop the backend before the stack-owned simulation is freed */
        MR_TEST_EXPECT_EQ_INT(mr_sim_uart_deinit(&drv), 0);
        MR_TEST_EXPECT_EQ_INT(ok, MR_TRUE);
    }
#endif /* defined(MR_USE_WIN_UART_TCP) */
}
#endif /* defined(MR_USE_DRIVER_UART) */

#if defined(MR_USE_DRIVER_CAN)
/* CAN event test state */
typedef struct win_can_events {
    mr_size_t ready;
    mr_size_t overflow;
    mr_size_t done;
    mr_size_t error;
    mr_can_event_data_t tx;
} win_can_events_t;

static void win_test_can_cb(mr_waiter_t *waiter, void *param,
                            mr_wait_event_t event, const void *data) {
    win_can_events_t *events;

    /* Record CAN events */
    MR_IGNORE(waiter);
    events = (win_can_events_t *)param;
    if (event == MR_CAN_WAIT_RX_READY) {
        events->ready++;
    } else if (event == MR_CAN_WAIT_RX_OVERFLOW) {
        events->overflow++;
    } else if (event == MR_CAN_WAIT_TX_DONE) {
        events->done++;
        events->tx = *(const mr_can_event_data_t *)data;
    } else if (event == MR_CAN_WAIT_TX_ERROR) {
        events->error++;
        events->tx = *(const mr_can_event_data_t *)data;
    }
}

MR_TEST(win_sim, can_filters_and_loopback) {
    mr_can_config_t config = {.bitrate = 500000U};
    mr_can_filter_t filter = {
        .id = 0x120U,
        .mask = 0x7f0U,
        .flags = MR_CAN_FILTER_RTR_MASK,
    };
    mr_can_frame_t frame
        = {.id = 0x123U, .marker = 7U, .len = 1U, .data = {42U}};
    mr_uint32_t events = MR_CAN_WAIT_RX_READY | MR_CAN_WAIT_RX_OVERFLOW;
    win_can_events_t results = {0};
    mr_can_frame_t rx;
    mr_can_state_t state;
    mr_sim_can_t sim;
    mr_driver_t drv;
    mr_waiter_t waiter;
    mr_size_t i;

    /* Init CAN controller */
    MR_TEST_ASSERT_EQ_INT(mr_sim_can_init(&drv, &sim), 0);
    MR_TEST_ASSERT_EQ_INT(mr_can_state(&drv, &state), 0);
    MR_TEST_EXPECT_EQ_INT(state.bus_state, MR_CAN_STATE_STOPPED);
    MR_TEST_EXPECT_EQ_INT(mr_can_recv(&drv, &rx), -MR_ENODEV);
    MR_TEST_ASSERT_EQ_INT(mr_can_configure(&drv, &config), 0);
    MR_TEST_ASSERT_EQ_INT(
        mr_waiter_init(&waiter, win_test_can_cb, &results, events), 0);
    MR_TEST_ASSERT_EQ_INT(mr_can_event_attach(&drv, &waiter), 0);
    MR_TEST_ASSERT_EQ_INT(mr_can_event_enable(&drv, events), 0);

    /* Check receive filters */
    MR_TEST_EXPECT_EQ_INT(mr_sim_can_rx_push(&drv, &frame), 0);
    MR_TEST_ASSERT_EQ_INT(mr_can_filter_add(&drv, &filter), 0);
    frame.flags = MR_CAN_FRAME_IDE;
    MR_TEST_EXPECT_EQ_INT(mr_sim_can_rx_push(&drv, &frame), 0);
    frame.flags = MR_CAN_FRAME_RTR;
    MR_TEST_EXPECT_EQ_INT(mr_sim_can_rx_push(&drv, &frame), 0);
    frame.flags = 0U;
    frame.id = 0x130U;
    MR_TEST_EXPECT_EQ_INT(mr_sim_can_rx_push(&drv, &frame), 0);
    frame.id = 0x123U;
    MR_TEST_ASSERT_EQ_INT(mr_sim_can_rx_push(&drv, &frame), 1);
    MR_TEST_EXPECT_EQ_UINT(results.ready, 1U);
    MR_TEST_ASSERT_EQ_INT(mr_can_recv(&drv, &rx), 1);
    MR_TEST_EXPECT_EQ_UINT(rx.marker, 0U);
    MR_TEST_EXPECT_EQ_UINT(rx.data[0], 42U);
    MR_TEST_ASSERT_EQ_INT(mr_can_filter_remove(&drv, 0U), 0);
    MR_TEST_EXPECT_EQ_INT(mr_sim_can_rx_push(&drv, &frame), 0);

    /* Check internal loopback and overflow event */
    config.mode = MR_CAN_MODE_INT_LOOPBACK;
    MR_TEST_ASSERT_EQ_INT(mr_can_configure(&drv, &config), 0);
    MR_TEST_ASSERT_EQ_INT(mr_can_filter_add(&drv, &filter), 0);
    MR_TEST_ASSERT_EQ_INT(mr_can_event_disable(&drv, MR_CAN_WAIT_RX_READY), 0);
    for (i = 0U; i < MR_SIM_CAN_FRAME_MAX; i++) {
        frame.data[0] = (mr_uint8_t)i;
        MR_TEST_ASSERT_EQ_INT(mr_can_send(&drv, &frame), 1);
    }
    MR_TEST_EXPECT_EQ_INT(mr_can_send(&drv, &frame), 1);
    MR_TEST_EXPECT_EQ_UINT(results.overflow, 1U);
    MR_TEST_EXPECT_EQ_UINT(results.ready, 1U);
    for (i = 0U; i < MR_SIM_CAN_FRAME_MAX; i++) {
        MR_TEST_ASSERT_EQ_INT(mr_can_recv(&drv, &rx), 1);
        MR_TEST_EXPECT_EQ_UINT(rx.data[0], i);
    }
    MR_TEST_EXPECT_EQ_INT(mr_can_recv(&drv, &rx), 0);

    /* Clear receive filters */
    MR_TEST_ASSERT_EQ_INT(mr_can_filter_clear(&drv), 0);
    MR_TEST_EXPECT_EQ_INT(mr_can_send(&drv, &frame), 1);
    MR_TEST_EXPECT_EQ_INT(mr_can_recv(&drv, &rx), 0);
    MR_TEST_EXPECT_EQ_INT(mr_can_del(&drv), 0);
    MR_TEST_EXPECT_EQ_INT(mr_waiter_del(&waiter), 0);
}

MR_TEST(win_sim, can_tx_completion_and_abort) {
    mr_can_config_t config = {.bitrate = 500000U};
    mr_can_frame_t frames[MR_SIM_CAN_FRAME_MAX + 1U] = {0};
    mr_uint32_t events = MR_CAN_WAIT_TX_DONE | MR_CAN_WAIT_TX_ERROR;
    win_can_events_t results = {0};
    mr_can_frame_t tx;
    mr_sim_can_t sim;
    mr_driver_t drv;
    mr_waiter_t waiter;
    mr_size_t i;

    /* Init CAN controller */
    MR_TEST_ASSERT_EQ_INT(mr_sim_can_init(&drv, &sim), 0);
    MR_TEST_ASSERT_EQ_INT(mr_can_configure(&drv, &config), 0);
    MR_TEST_ASSERT_EQ_INT(
        mr_waiter_init(&waiter, win_test_can_cb, &results, events), 0);
    MR_TEST_ASSERT_EQ_INT(mr_can_event_attach(&drv, &waiter), 0);
    MR_TEST_ASSERT_EQ_INT(mr_can_event_enable(&drv, events), 0);

    /* Fill TX queue */
    for (i = 0U; i < MR_ARRAY_SIZE(frames); i++) {
        frames[i].marker = (mr_uint16_t)i;
    }
    MR_TEST_ASSERT_EQ_INT(mr_can_write(&drv, frames, MR_ARRAY_SIZE(frames)),
                          MR_SIM_CAN_FRAME_MAX);
    MR_TEST_EXPECT_EQ_INT(mr_can_send(&drv, frames), -MR_EAGAIN);
    MR_TEST_EXPECT_EQ_INT(mr_can_configure(&drv, &config), -MR_EBUSY);
    MR_TEST_EXPECT_EQ_UINT(results.done, 0U);

    /* Cancel queued frame */
    MR_TEST_EXPECT_EQ_INT(mr_can_tx_cancel(&drv, 1U), 0);
    MR_TEST_EXPECT_EQ_INT(mr_can_tx_cancel(&drv, 1U), -MR_ENOENT);
    MR_TEST_EXPECT_EQ_UINT(results.error, 1U);
    MR_TEST_EXPECT_EQ_UINT(results.tx.marker, 1U);
    MR_TEST_EXPECT_EQ_UINT(results.tx.flags, MR_CAN_TX_ABORTED);

    /* Complete frames in order */
    MR_TEST_ASSERT_EQ_INT(mr_sim_can_tx_pop(&drv, &tx), 1);
    MR_TEST_EXPECT_EQ_UINT(results.tx.marker, 0U);
    MR_TEST_EXPECT_EQ_UINT(results.tx.flags, MR_CAN_TX_NONE);
    MR_TEST_ASSERT_EQ_INT(mr_sim_can_tx_pop(&drv, &tx), 1);
    MR_TEST_EXPECT_EQ_UINT(tx.marker, 2U);
    MR_TEST_EXPECT_EQ_UINT(results.tx.marker, 2U);
    MR_TEST_EXPECT_EQ_UINT(results.done, 2U);

    /* Abort pending frames */
    MR_TEST_EXPECT_EQ_INT(mr_can_tx_abort(&drv), 0);
    MR_TEST_EXPECT_EQ_UINT(results.error, MR_SIM_CAN_FRAME_MAX - 2U);
    MR_TEST_EXPECT_EQ_INT(mr_sim_can_tx_pop(&drv, &tx), 0);

    /* Check final TX event on delete */
    MR_TEST_ASSERT_EQ_INT(mr_can_send(&drv, &frames[3]), 1);
    MR_TEST_EXPECT_EQ_INT(mr_can_del(&drv), 0);
    MR_TEST_EXPECT_EQ_UINT(results.error, MR_SIM_CAN_FRAME_MAX - 1U);
    MR_TEST_EXPECT_EQ_UINT(results.tx.marker, 3U);
    MR_TEST_EXPECT_EQ_UINT(results.tx.flags, MR_CAN_TX_ABORTED);
    MR_TEST_EXPECT_EQ_INT(mr_waiter_del(&waiter), 0);
}

#if defined(MR_USE_DRIVER_CAN_FD)
MR_TEST(win_sim, can_fd_external_loopback) {
    mr_can_config_t config
        = {.bitrate = 500000U, .mode = MR_CAN_MODE_EXT_LOOPBACK};
    mr_can_filter_t filter = {.flags = MR_CAN_FILTER_IDE};
    mr_can_frame_t frame = {
        .id = MR_CAN_EXT_ID_MAX,
        .flags = MR_CAN_FRAME_IDE | MR_CAN_FRAME_FDF | MR_CAN_FRAME_BRS,
        .len = MR_CAN_FD_DATA_MAX,
    };
    mr_can_frame_t rx;
    mr_sim_can_t sim;
    mr_driver_t drv;

    /* Check FD and BRS support */
    MR_TEST_ASSERT_EQ_INT(mr_sim_can_init(&drv, &sim), 0);
    MR_TEST_ASSERT_EQ_INT(mr_can_configure(&drv, &config), 0);
    MR_TEST_EXPECT_EQ_INT(mr_can_send(&drv, &frame), -MR_ENOSYS);
    config.fd = 1U;
    MR_TEST_ASSERT_EQ_INT(mr_can_configure(&drv, &config), 0);
    MR_TEST_EXPECT_EQ_INT(mr_can_send(&drv, &frame), -MR_ENOSYS);

    /* Check FD payload loopback */
    config.data_bitrate = 2000000U;
    MR_TEST_ASSERT_EQ_INT(mr_can_configure(&drv, &config), 0);
    MR_TEST_ASSERT_EQ_INT(mr_can_filter_add(&drv, &filter), 0);
    frame.data[63] = 0xa5U;
    MR_TEST_ASSERT_EQ_INT(mr_can_send(&drv, &frame), 1);
    MR_TEST_EXPECT_EQ_INT(mr_can_recv(&drv, &rx), 0);
    MR_TEST_ASSERT_EQ_INT(mr_sim_can_tx_pop(&drv, &rx), 1);
    MR_TEST_ASSERT_EQ_INT(mr_can_recv(&drv, &rx), 1);
    MR_TEST_EXPECT_EQ_UINT(rx.id, frame.id);
    MR_TEST_EXPECT_EQ_UINT(rx.flags, frame.flags);
    MR_TEST_EXPECT_EQ_UINT(rx.len, frame.len);
    MR_TEST_EXPECT_EQ_UINT(rx.data[63], 0xa5U);
    MR_TEST_EXPECT_EQ_INT(mr_can_del(&drv), 0);
}
#endif /* defined(MR_USE_DRIVER_CAN_FD) */
#endif /* defined(MR_USE_DRIVER_CAN) */

#if defined(MR_USE_DRIVER_I2C) && defined(MR_USE_DRIVER_SPI)
MR_TEST(win_sim, i2c_and_spi_eeprom) {
    mr_driver_t i2c_drv, spi_drv;
    mr_sim_i2c_t i2c_sim;
    mr_sim_spi_t spi_sim;
    mr_sim_i2c_eeprom_t i2c_ee;
    mr_sim_spi_eeprom_t spi_ee;
    mr_uint8_t ee_mem[256];
    mr_uint8_t wcmd[5] = {0x10, 0xDE, 0xAD, 0xBE, 0xEF};
    mr_uint8_t raddr = 0x10;
    mr_uint8_t rdata[4] = {0};
    mr_i2c_msg_t i2c_wr
        = {.addr = 0x50, .flags = MR_I2C_MSG_WRITE, .buf = wcmd, .len = 5};
    mr_i2c_msg_t i2c_rd[2] = {
        {.addr = 0x50, .flags = MR_I2C_MSG_WRITE, .buf = &raddr, .len = 1},
        {.addr = 0x50,  .flags = MR_I2C_MSG_READ,  .buf = rdata, .len = 4},
    };
    mr_i2c_msg_t i2c_nack
        = {.addr = 0x51, .flags = MR_I2C_MSG_READ, .buf = rdata, .len = 1};
    mr_spi_config_t spi_config = {
        .clock_rate = 1000000U,
        .data_bits = 8U,
        .mode = MR_SPI_MODE_0,
        .bit_order = MR_SPI_BIT_ORDER_MSB,
        .role = MR_SPI_ROLE_MASTER,
    };
    mr_uint8_t spi_wren = 0x06U;
    mr_uint8_t spi_wr_hdr[2] = {0x02U, 0x20U};
    mr_uint8_t spi_wr_data[4] = {0x11, 0x22, 0x33, 0x44};
    mr_uint8_t spi_rd_hdr[2] = {0x03U, 0x20U};
    mr_spi_msg_t spi_m_wren = {.tx_buf = &spi_wren, .tx_len = 1};
    mr_spi_msg_t spi_m_wr[2] = {
        { .tx_buf = spi_wr_hdr, .tx_len = 2},
        {.tx_buf = spi_wr_data, .tx_len = 4},
    };
    mr_spi_msg_t spi_m_rd[2] = {
        {.tx_buf = spi_rd_hdr, .tx_len = 2},
        {     .rx_buf = rdata, .rx_len = 4},
    };

    /* Check simulated I2C EEPROM */
    mr_memset(ee_mem, 0xFF, sizeof(ee_mem));
    MR_TEST_ASSERT_EQ_INT(mr_sim_i2c_init(&i2c_drv, &i2c_sim), 0);
    MR_TEST_ASSERT_EQ_INT(mr_sim_i2c_eeprom_attach(&i2c_drv, &i2c_ee, 0x50,
                                                   ee_mem, sizeof(ee_mem), 1U),
                          0);
    MR_TEST_ASSERT_EQ_INT((int)mr_i2c_transfer(&i2c_drv, &i2c_wr, 1U), 1);
    MR_TEST_ASSERT_EQ_INT((int)mr_i2c_transfer(&i2c_drv, i2c_rd, 2U), 2);
    MR_TEST_EXPECT_EQ_INT(mr_memcmp(rdata, &wcmd[1], 4U), 0);
    MR_TEST_EXPECT_EQ_UINT(i2c_ee.cursor, 0x14U);
    MR_TEST_EXPECT_EQ_INT(mr_i2c_probe(&i2c_drv, 0x50U, MR_FALSE), 0);
    MR_TEST_EXPECT_EQ_UINT(i2c_ee.cursor, 0x14U);
    MR_TEST_EXPECT_EQ_INT(mr_memcmp(&ee_mem[0x10U], &wcmd[1], 4U), 0);
    MR_TEST_EXPECT_EQ_INT(mr_i2c_probe(&i2c_drv, 0x51U, MR_FALSE), -MR_ENOENT);
    MR_TEST_EXPECT_EQ_INT(mr_i2c_probe(&i2c_drv, 0x50U, MR_TRUE), -MR_ENOENT);
    MR_TEST_EXPECT_EQ_INT(mr_i2c_probe(&i2c_drv, 0x80U, MR_FALSE), -MR_EINVAL);
    MR_TEST_EXPECT_EQ_INT(mr_i2c_probe(&i2c_drv, 0x400U, MR_TRUE), -MR_EINVAL);
    MR_TEST_EXPECT_EQ_INT((int)mr_i2c_transfer(&i2c_drv, &i2c_nack, 1U),
                          -MR_ENOENT);
    mr_driver_shutdown(&i2c_drv);
    mr_i2c_del(&i2c_drv);

    /* Check simulated SPI EEPROM */
    mr_memset(ee_mem, 0xFF, sizeof(ee_mem));
    mr_memset(rdata, 0, sizeof(rdata));
    MR_TEST_ASSERT_EQ_INT(mr_sim_spi_init(&spi_drv, &spi_sim, 4U), 0);
    MR_TEST_ASSERT_EQ_INT(mr_spi_configure(&spi_drv, 0U, &spi_config), 0);
    MR_TEST_ASSERT_EQ_INT(mr_sim_spi_eeprom_attach(&spi_drv, &spi_ee, 0U,
                                                   ee_mem, sizeof(ee_mem), 1U),
                          0);
    MR_TEST_ASSERT_EQ_INT((int)mr_spi_transfer(&spi_drv, 0U, &spi_m_wren, 1U),
                          1);
    MR_TEST_ASSERT_EQ_INT((int)mr_spi_transfer(&spi_drv, 0U, spi_m_wr, 2U), 2);
    MR_TEST_ASSERT_EQ_INT((int)mr_spi_transfer(&spi_drv, 0U, spi_m_rd, 2U), 2);
    MR_TEST_EXPECT_EQ_INT(mr_memcmp(rdata, spi_wr_data, 4U), 0);
    mr_driver_shutdown(&spi_drv);
    mr_spi_del(&spi_drv);
}
#endif /* defined(MR_USE_DRIVER_I2C) && defined(MR_USE_DRIVER_SPI) */
#endif /* defined(MR_USE_TEST) && defined(MR_USE_WIN) */
