/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "conditions/res_auto_idle_listener.h"

#ifdef CAR_PLATFORM

#include <chrono>
#include <memory>
#include <thread>
#include <gtest/gtest.h>

#include "res_type.h"
#include "work_condition.h"
#include "work_event_handler.h"
#include "work_policy_manager.h"
#include "work_queue_manager.h"
#include "work_sched_constants.h"
#include "work_sched_data_manager.h"
#include "work_scheduler_service.h"
#include "work_status.h"

using namespace testing::ext;

namespace OHOS {
namespace WorkScheduler {
namespace {
const int32_t WAIT_INTERVAL_MS = 10;
const int32_t WAIT_TIMEOUT_MS = 2000;

bool WaitForDeepIdle(bool expected, int32_t timeoutMs)
{
    auto dataManager = DelayedSingleton<DataManager>::GetInstance();
    int32_t waitedMs = 0;
    while (dataManager->GetDeepIdle() != expected) {
        if (waitedMs >= timeoutMs) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(WAIT_INTERVAL_MS));
        waitedMs += WAIT_INTERVAL_MS;
    }
    return true;
}

std::shared_ptr<AppExecFwk::EventRunner> CreateEventRunner()
{
    return AppExecFwk::EventRunner::Create("ResAutoIdleListenerTest", AppExecFwk::ThreadMode::FFRT);
}
} // namespace

class ResAutoIdleListenerTest : public testing::Test {
public:
    static void SetUpTestCase();
    static void TearDownTestCase() {}
    void SetUp();
    void TearDown();

    static std::shared_ptr<WorkSchedulerService> service_;
    static std::shared_ptr<WorkQueueManager> workQueueManager_;
    static std::shared_ptr<WorkEventHandler> handler_;
};

std::shared_ptr<WorkSchedulerService> ResAutoIdleListenerTest::service_ = nullptr;
std::shared_ptr<WorkQueueManager> ResAutoIdleListenerTest::workQueueManager_ = nullptr;
std::shared_ptr<WorkEventHandler> ResAutoIdleListenerTest::handler_ = nullptr;

void ResAutoIdleListenerTest::SetUpTestCase()
{
    service_ = std::make_shared<WorkSchedulerService>();
    service_->eventRunner_ = CreateEventRunner();
    handler_ = std::make_shared<WorkEventHandler>(service_->eventRunner_, service_);
    service_->handler_ = handler_;
    workQueueManager_ = std::make_shared<WorkQueueManager>(service_);
    service_->workQueueManager_ = workQueueManager_;
}

void ResAutoIdleListenerTest::SetUp()
{
    DelayedSingleton<DataManager>::GetInstance()->SetDeepIdle(false);
    service_->handler_ = handler_;
    service_->ready_ = false;
    service_->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service_);
    service_->workQueueManager_ = workQueueManager_;
}

void ResAutoIdleListenerTest::TearDown()
{
    DelayedSingleton<DataManager>::GetInstance()->SetDeepIdle(false);
    service_->ready_ = false;
    service_->handler_ = nullptr;
}

/**
 * @tc.name: Start_RegistersInnerListener
 * @tc.desc: Test Start creates and stores an inner listener on the first call.
 * @tc.type: FUNC
 */
HWTEST_F(ResAutoIdleListenerTest, Start_RegistersInnerListener, TestSize.Level1)
{
    auto listener = std::make_shared<ResAutoIdleListener>(workQueueManager_, service_);
    EXPECT_EQ(listener->Start(), true);
    ASSERT_NE(listener->innerListener_.GetRefPtr(), nullptr);
    auto innerListener = static_cast<ResAutoIdleListener::InnerEventListener*>(
        listener->innerListener_.GetRefPtr());
    ASSERT_EQ(innerListener->outer_.lock().get(), listener.get());
    listener->Stop();
}

/**
 * @tc.name: Start_WhenAlreadyRegistered_KeepsSingleInnerListener
 * @tc.desc: Test a second Start call is a no-op and keeps the same inner listener instance.
 * @tc.type: FUNC
 */
HWTEST_F(ResAutoIdleListenerTest, Start_WhenAlreadyRegistered_KeepsSingleInnerListener, TestSize.Level1)
{
    auto listener = std::make_shared<ResAutoIdleListener>(workQueueManager_, service_);
    ASSERT_TRUE(listener->Start());
    sptr<ResourceSchedule::ResSchedEventListener> firstListener = listener->innerListener_;
    EXPECT_TRUE(listener->Start());
    EXPECT_EQ(listener->innerListener_.GetRefPtr(), firstListener.GetRefPtr());
    listener->Stop();
}

/**
 * @tc.name: Stop_ClearsInnerListener
 * @tc.desc: Test Stop releases the inner listener and repeated Stop stays successful.
 * @tc.type: FUNC
 */
HWTEST_F(ResAutoIdleListenerTest, Stop_ClearsInnerListener, TestSize.Level1)
{
    auto listener = std::make_shared<ResAutoIdleListener>(workQueueManager_, service_);
    ASSERT_TRUE(listener->Start());
    EXPECT_TRUE(listener->Stop());
    EXPECT_EQ(listener->innerListener_, nullptr);
    EXPECT_TRUE(listener->Stop());
}

/**
 * @tc.name: OnConditionChanged_DoesNotChangeDeepIdleState_NoThrow
 * @tc.desc: Test OnConditionChanged with an available queue manager does not alter the deep idle state.
 * @tc.type: FUNC
 */
HWTEST_F(ResAutoIdleListenerTest, OnConditionChanged_DoesNotChangeDeepIdleState_NoThrow, TestSize.Level1)
{
    DelayedSingleton<DataManager>::GetInstance()->SetDeepIdle(true);
    auto listener = std::make_shared<ResAutoIdleListener>(workQueueManager_, service_);
    auto conditionVal = std::make_shared<DetectorValue>(DEFAULT_SA_ID, 0, true, "");
    listener->OnConditionChanged(WorkCondition::Type::DEEP_IDLE, conditionVal);
    // The condition notification does not carry enter/exit semantics, so the deep idle state is untouched.
    EXPECT_EQ(DelayedSingleton<DataManager>::GetInstance()->GetDeepIdle(), true);
}

/**
 * @tc.name: OnConditionChanged_WhenWorkQueueManagerIsNull_DoesNotChangeDeepIdleState
 * @tc.desc: Test OnConditionChanged with a null queue manager leaves the deep idle state untouched.
 * @tc.type: FUNC
 */
HWTEST_F(ResAutoIdleListenerTest, OnConditionChanged_WhenWorkQueueManagerIsNull_DoesNotChangeDeepIdleState,
    TestSize.Level1)
{
    DelayedSingleton<DataManager>::GetInstance()->SetDeepIdle(false);
    auto listener = std::make_shared<ResAutoIdleListener>(nullptr, service_);
    listener->OnConditionChanged(WorkCondition::Type::DEEP_IDLE, std::make_shared<DetectorValue>(0, 0, true, ""));
    EXPECT_FALSE(DelayedSingleton<DataManager>::GetInstance()->GetDeepIdle());
}

/**
 * @tc.name: HandleEventValue_EnterEvent_SetsDeepIdle
 * @tc.desc: Test event value 0 sets the deep idle state through the posted handler task.
 * @tc.type: FUNC
 */
HWTEST_F(ResAutoIdleListenerTest, HandleEventValue_EnterEvent_SetsDeepIdle, TestSize.Level1)
{
    auto listener = std::make_shared<ResAutoIdleListener>(workQueueManager_, service_);
    listener->HandleEventValue(0);
    EXPECT_TRUE(WaitForDeepIdle(true, WAIT_TIMEOUT_MS));
}

/**
 * @tc.name: HandleEventValue_EnterEventWhenAlreadyDeepIdle_KeepsState
 * @tc.desc: Test a repeated enter event keeps the deep idle state set.
 * @tc.type: FUNC
 */
HWTEST_F(ResAutoIdleListenerTest, HandleEventValue_EnterEventWhenAlreadyDeepIdle_KeepsState, TestSize.Level1)
{
    DelayedSingleton<DataManager>::GetInstance()->SetDeepIdle(true);
    auto listener = std::make_shared<ResAutoIdleListener>(workQueueManager_, service_);
    listener->HandleEventValue(0);
    EXPECT_TRUE(WaitForDeepIdle(true, WAIT_TIMEOUT_MS));
}

/**
 * @tc.name: HandleEventValue_ExitEvent_ClearsDeepIdle
 * @tc.desc: Test event value 1 clears the deep idle state and stops deep idle works.
 * @tc.type: FUNC
 */
HWTEST_F(ResAutoIdleListenerTest, HandleEventValue_ExitEvent_ClearsDeepIdle, TestSize.Level1)
{
    DelayedSingleton<DataManager>::GetInstance()->SetDeepIdle(true);
    service_->ready_ = true;
    auto listener = std::make_shared<ResAutoIdleListener>(workQueueManager_, service_);
    listener->HandleEventValue(1);
    EXPECT_TRUE(WaitForDeepIdle(false, WAIT_TIMEOUT_MS));
}

/**
 * @tc.name: HandleEventValue_ExitEventWhenNotDeepIdle_KeepsState
 * @tc.desc: Test an exit event outside deep idle leaves the deep idle state cleared.
 * @tc.type: FUNC
 */
HWTEST_F(ResAutoIdleListenerTest, HandleEventValue_ExitEventWhenNotDeepIdle_KeepsState, TestSize.Level1)
{
    DelayedSingleton<DataManager>::GetInstance()->SetDeepIdle(false);
    auto listener = std::make_shared<ResAutoIdleListener>(workQueueManager_, service_);
    listener->HandleEventValue(1);
    EXPECT_TRUE(WaitForDeepIdle(false, WAIT_TIMEOUT_MS));
}

/**
 * @tc.name: HandleEventValue_InvalidValue_KeepsDeepIdle
 * @tc.desc: Test an event value other than 0/1 is ignored and keeps the current deep idle state.
 * @tc.type: FUNC
 */
HWTEST_F(ResAutoIdleListenerTest, HandleEventValue_InvalidValue_KeepsDeepIdle, TestSize.Level1)
{
    DelayedSingleton<DataManager>::GetInstance()->SetDeepIdle(true);
    auto listener = std::make_shared<ResAutoIdleListener>(workQueueManager_, service_);
    listener->HandleEventValue(2);
    EXPECT_EQ(DelayedSingleton<DataManager>::GetInstance()->GetDeepIdle(), true);
}

/**
 * @tc.name: HandleEventValue_WhenServiceIsNull_KeepsDeepIdle
 * @tc.desc: Test a null service prevents any deep idle state change.
 * @tc.type: FUNC
 */
HWTEST_F(ResAutoIdleListenerTest, HandleEventValue_WhenServiceIsNull_KeepsDeepIdle, TestSize.Level1)
{
    auto listener = std::make_shared<ResAutoIdleListener>(workQueueManager_, nullptr);
    listener->HandleEventValue(0);
    EXPECT_FALSE(DelayedSingleton<DataManager>::GetInstance()->GetDeepIdle());
}

/**
 * @tc.name: HandleEventValue_WhenHandlerIsNull_KeepsDeepIdle
 * @tc.desc: Test a null handler prevents the posted task from changing the deep idle state.
 * @tc.type: FUNC
 */
HWTEST_F(ResAutoIdleListenerTest, HandleEventValue_WhenHandlerIsNull_KeepsDeepIdle, TestSize.Level1)
{
    service_->handler_ = nullptr;
    auto listener = std::make_shared<ResAutoIdleListener>(workQueueManager_, service_);
    listener->HandleEventValue(0);
    EXPECT_FALSE(DelayedSingleton<DataManager>::GetInstance()->GetDeepIdle());
}

/**
 * @tc.name: OnReceiveEvent_MatchingEvent_SetsDeepIdle
 * @tc.desc: Test the inner listener forwards a matching deep idle event to HandleEventValue.
 * @tc.type: FUNC
 */
HWTEST_F(ResAutoIdleListenerTest, OnReceiveEvent_MatchingEvent_SetsDeepIdle, TestSize.Level1)
{
    auto listener = std::make_shared<ResAutoIdleListener>(workQueueManager_, service_);
    sptr<ResAutoIdleListener::InnerEventListener> innerListener =
        new (std::nothrow) ResAutoIdleListener::InnerEventListener(*listener);
    ASSERT_TRUE(innerListener != nullptr);
    innerListener->OnReceiveEvent(ResourceSchedule::ResType::EventType::EVENT_TYPE_DEEP_IDLE_MODE, 0, {});
    EXPECT_TRUE(WaitForDeepIdle(true, WAIT_TIMEOUT_MS));
}

/**
 * @tc.name: OnReceiveEvent_UnmatchedEvent_IgnoresEvent
 * @tc.desc: Test the inner listener ignores events whose type is not the deep idle work event.
 * @tc.type: FUNC
 */
HWTEST_F(ResAutoIdleListenerTest, OnReceiveEvent_UnmatchedEvent_IgnoresEvent, TestSize.Level1)
{
    auto listener = std::make_shared<ResAutoIdleListener>(workQueueManager_, service_);
    sptr<ResAutoIdleListener::InnerEventListener> innerListener =
        new (std::nothrow) ResAutoIdleListener::InnerEventListener(*listener);
    ASSERT_TRUE(innerListener != nullptr);
    innerListener->OnReceiveEvent(
        ResourceSchedule::ResType::EventType::EVENT_TYPE_DEEP_IDLE_MODE + 1, 0, {});
    EXPECT_FALSE(DelayedSingleton<DataManager>::GetInstance()->GetDeepIdle());
}
} // namespace WorkScheduler
} // namespace OHOS
#endif // CAR_PLATFORM
