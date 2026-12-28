#pragma once

// A missing or invalid field is unknown, including in a partial save.
struct BO1CampaignInfo {
    int resume=-1, intel=-1, five=-1, arcade=-1;
};
BO1CampaignInfo BO1_CampaignInfo();
