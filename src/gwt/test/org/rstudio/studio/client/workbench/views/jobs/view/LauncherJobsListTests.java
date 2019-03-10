/*
* LauncherJobsListTests.java
 *
 * Copyright (C) 2009-19 by RStudio, Inc.
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */
package org.rstudio.studio.client.workbench.views.jobs.view;

import com.google.gwt.core.client.JsArrayString;
import com.google.gwt.junit.client.GWTTestCase;

import junit.framework.Assert;
import org.rstudio.studio.client.server.ServerRequestCallback;
import org.rstudio.studio.client.workbench.prefs.model.UIPrefsAccessor;
import org.rstudio.studio.client.workbench.views.jobs.model.Job;
import org.rstudio.studio.client.workbench.views.jobs.model.JobConstants;
import org.rstudio.studio.client.workbench.views.jobs.model.LauncherJobManager;

import java.util.ArrayList;
import java.util.List;

public class LauncherJobsListTests extends GWTTestCase
{
   private class FakeLauncherJobManager extends LauncherJobManager
   {
      public void startTrackingAllJobStatuses()
      {
      }
   
      public void stopTrackingAllJobStatuses()
      {
      }
   
      public void controlLauncherJob(String jobId, String operation, ServerRequestCallback<Boolean> callback)
      {
      }
   };
   
   private class FakeSortOrderPref implements LauncherJobsList.SortOrder
   {
      @Override
      public int getSortOrder() { return sortOrder_; }
   
      @Override
      public void setSortOrder(int sortOrder) { sortOrder_ = sortOrder; }
      
      private int sortOrder_ = UIPrefsAccessor.JOBS_SORT_RECORDED;
   }
   
   private final native JsArrayString emptyJsArrayString() /*-{
      return [];
   }-*/;

   private Job getJob1()
   {
      return new Job()
      {{
         id = "12345";
         name = "Job1";
         recorded = 5;
         started = 10;
         elapsed = 20;
         received = 30;
         completed = 0;
         progress = 5;
         max = 10;
         state = JobConstants.STATE_RUNNING;
         type = JobConstants.JOB_TYPE_LAUNCHER;
         actions = emptyJsArrayString();
      }};
   }

   private Job getJob2()
   {
      return new Job()
      {{
         id = "1267890";
         name = "Job2";
         recorded = 10;
         started = 10;
         elapsed = 20;
         received = 30;
         completed = 0;
         progress = 5;
         max = 10;
         state = JobConstants.STATE_RUNNING;
         type = JobConstants.JOB_TYPE_LAUNCHER;
         actions = emptyJsArrayString();
      }};
   }

   private Job getJob3()
   {
      return new Job()
      {{
         id = "abcdef32";
         name = "Job3";
         recorded = 15;
         started = 10;
         elapsed = 20;
         received = 30;
         completed = 0;
         progress = 5;
         max = 10;
         state = JobConstants.STATE_RUNNING;
         type = JobConstants.JOB_TYPE_LAUNCHER;
         actions = emptyJsArrayString();
      }};
   }
   
   private Job getJob4()
   {
      return new Job()
      {{
         id = "4444444";
         name = "Job4";
         recorded = 20;
         started = 10;
         elapsed = 20;
         received = 30;
         completed = 0;
         progress = 5;
         max = 10;
         state = JobConstants.STATE_IDLE;
         type = JobConstants.JOB_TYPE_LAUNCHER;
         actions = emptyJsArrayString();
      }};
   }
   
   private Job getJob5()
   {
      return new Job()
      {{
         id = "5555555";
         name = "Job5";
         recorded = 25;
         started = 10;
         elapsed = 20;
         received = 30;
         completed = 0;
         progress = 5;
         max = 10;
         state = JobConstants.STATE_SUCCEEDED;
         type = JobConstants.JOB_TYPE_LAUNCHER;
         actions = emptyJsArrayString();
      }};
   }
   
   @Override
   public String getModuleName()
   {
      return "org.rstudio.studio.RStudioTests";
   }

   /**
    * Verify we can create an instance in the test harness
    */
   public void testAllocate()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(),
            new FakeLauncherJobManager());
      
      Assert.assertTrue(true);
   }

   // add ------------------------------------------------------

   /**
    * Verify we can add a single Job
    */
   public void testAddOneJob()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(),
            new FakeLauncherJobManager());
   
      Job job1 = getJob1();

      Assert.assertTrue(list.addJob(job1));
      Assert.assertEquals(list.jobCount(), 1);
   }

   /**
    * Verify we can add a single Job and fetch it
    */
   public void testAddFetchJob()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(), 
            new FakeLauncherJobManager());
      
      Job job1 = getJob1();
      String id = job1.id;

      Assert.assertTrue(list.addJob(job1));
      Job fetchedJob = list.getJob(id);
      Assert.assertNotNull(fetchedJob);
      Assert.assertEquals(fetchedJob.id, id);
   }

   /**
    * Verify we get null if we try to fetch job from empty list.
    */
   public void testFetchBogusJob()
   {
       LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(), 
            new FakeLauncherJobManager());
       
      Job fetchedJob = list.getJob("foo");
      Assert.assertNull(fetchedJob);
   }

   /**
    * Verify we can add a single Job and get null if we try to fetch a
    * job that isn't there
    */
   public void testAddFetchBogusJob()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(),
            new FakeLauncherJobManager());
   
      Job job1 = getJob1();
      String id = job1.id;

      Assert.assertTrue(list.addJob(job1));
      Job fetchedJob = list.getJob(id + "foo");
      Assert.assertNull(fetchedJob);
   }

   /**
    * Verify we can add a single job and get back the JobItem
    */
   public void testAddOneJobWithNotify()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(),
            new FakeLauncherJobManager());
   
      Job job1 = getJob1();
      String id = job1.id;

      Assert.assertTrue(list.addJob(job1));
      Job addedJob = list.getJob(id);
      Assert.assertEquals(addedJob.id, id);
   }

    /**
    * Verify we can add multiple jobs
    */
   public void testAddThreeJobs()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(),
            new FakeLauncherJobManager());
   
      Job job1 = getJob1();
      String id1 = job1.id;
      Job job2 = getJob2();
      String id2 = job2.id;
      Job job3 = getJob3();
      String id3 = job3.id;

      Assert.assertTrue(list.addJob(job1));
      Job addedJob = list.getJob(id1);
      Assert.assertEquals(addedJob.id, id1);
      
      Assert.assertTrue(list.addJob(job2));
      Job addedJob2 = list.getJob(id2);
      Assert.assertEquals(addedJob2.id, id2);
      
      Assert.assertTrue(list.addJob(job3));
      Job addedJob3 = list.getJob(id3);
      Assert.assertEquals(addedJob3.id, id3);
   }

   /**
    * Verify that trying to add the same job id is a no-op.
    */
   public void testAddThreeJobsWithDups()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(),
            new FakeLauncherJobManager());
   
      Job job1 = getJob1();
      Job job2 = getJob2();
      Job job3 = getJob3();

      Assert.assertTrue(list.addJob(job1));
      Assert.assertTrue(list.addJob(job2));
      Assert.assertTrue(list.addJob(job3));

      Assert.assertEquals(3, list.jobCount());

      Assert.assertFalse(list.addJob(job2));
      Assert.assertEquals(3, list.jobCount());
   }

   /**
    * Verify returned list of jobs is correct size.
    */
   public void testGettingList()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(),
            new FakeLauncherJobManager());

      Job job1 = getJob1();
      Job job2 = getJob2();
      Job job3 = getJob3();

      Assert.assertTrue(list.addJob(job2));
      Assert.assertTrue(list.addJob(job3));
      Assert.assertTrue(list.addJob(job1));

      List<Job> jobs = list.getJobs();
      Assert.assertEquals(3, jobs.size());
   }

   /**
    * Verify added jobs are not sorted. Add is the one way to put things in the
    * list that doesn't do any sorting; most recently added goes at the top
    * of the list (position 0).
    */
   public void testAddSortOrder()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(),
            new FakeLauncherJobManager());

      Job job1 = getJob1();
      String id1 = job1.id;
      Job job2 = getJob2();
      String id2 = job2.id;
      Job job3 = getJob3();
      String id3 = job3.id;

      // adding in a different order than their "recorded" time to validate
      // we aren't getting them back in "recorded" order but rather in the
      // order they were added (most recently added earliest in the list).
      Assert.assertTrue(list.addJob(job2));
      Assert.assertTrue(list.addJob(job3));
      Assert.assertTrue(list.addJob(job1));

      List<Job> jobs = list.getJobs();

      Job fetchJob1 = jobs.get(0);
      Job fetchJob2 = jobs.get(2);
      Job fetchJob3 = jobs.get(1);

      Assert.assertEquals(id1, fetchJob1.id);
      Assert.assertEquals(id2, fetchJob2.id);
      Assert.assertEquals(id3, fetchJob3.id);
   }

   //  Insert --------------------------------------------------

   /**
    * Verify we can insert a single Job
    */
   public void testInsertOneJob()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(),
            new FakeLauncherJobManager());

      Job job1 = getJob1();

      Assert.assertTrue(list.insertJob(job1));
      Assert.assertEquals(list.jobCount(), 1);
   }

   /**
    * Verify we can insert a single Job and fetch it
    */
   public void testInsertFetchJob()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(),
            new FakeLauncherJobManager());

      Job job1 = getJob1();
      String id = job1.id;

      Assert.assertTrue(list.insertJob(job1));
      Job fetchedJob = list.getJob(id);
      Assert.assertNotNull(fetchedJob);
      Assert.assertEquals(fetchedJob.id, id);
   }

   /**
    * Verify we can insert a single job and get back the Job
    */
   public void testInsertOneJobWithNotify()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(),
            new FakeLauncherJobManager());

      Job job1 = getJob1();
      String id = job1.id;

      Assert.assertTrue(list.insertJob(job1));
      Job insertedJob = list.getJob(id);
      Assert.assertEquals(insertedJob.id, id);
   }

    /**
    * Verify we can insert multiple jobs
    */
   public void testInsertThreeJobs()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(),
            new FakeLauncherJobManager());

      Job job1 = getJob1();
      String id1 = job1.id;
      Job job2 = getJob2();
      String id2 = job2.id;
      Job job3 = getJob3();
      String id3 = job3.id;

      Assert.assertTrue(list.insertJob(job1));
      Job insertedJob = list.getJob(id1);
      Assert.assertEquals(insertedJob.id, id1);
      
      Assert.assertTrue(list.insertJob(job2));
      Job insertedJob2 = list.getJob(id2);
      Assert.assertEquals(insertedJob2.id, id2);
      
      Assert.assertTrue(list.insertJob(job3));
      Job insertedJob3 = list.getJob(id3); 
      Assert.assertEquals(insertedJob3.id, id3);
   }

   /**
    * Verify that trying to insert the same job id is a no-op.
    */
   public void testInsertThreeJobsWithDups()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(),
            new FakeLauncherJobManager());

      Job job1 = getJob1();
      Job job2 = getJob2();
      Job job3 = getJob3();

      Assert.assertTrue(list.insertJob(job1));
      Assert.assertTrue(list.insertJob(job2));
      Assert.assertTrue(list.insertJob(job3));

      Assert.assertEquals(3, list.jobCount());

      Assert.assertFalse(list.insertJob(job2));
      Assert.assertEquals(3, list.jobCount());
   }

   /**
    * Verify returned list of inserted jobs is correct size.
    */
   public void testInsertedGettingList()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(),
            new FakeLauncherJobManager());

      Job job1 = getJob1();
      Job job2 = getJob2();
      Job job3 = getJob3();

      Assert.assertTrue(list.insertJob(job2));
      Assert.assertTrue(list.insertJob(job3));
      Assert.assertTrue(list.insertJob(job1));

      List<Job> jobs = list.getJobs();
      Assert.assertEquals(3, jobs.size());
   }

   /**
    * Verify inserted jobs are sorted by "recorded" field. The most recently
    * recorded (highest value) should appear earliest in the list.
    */
   public void testInsertSortOrder()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(),
            new FakeLauncherJobManager());

      Job job1 = getJob1();
      String id1 = job1.id;
      Job job2 = getJob2();
      String id2 = job2.id;
      Job job3 = getJob3();
      String id3 = job3.id;

      // adding in a different order than their "recorded" time to validate
      // they are being sorted when added
      list.insertJob(job2); // middle-aged should come back in middle of pack
      list.insertJob(job3); // newest, should be at beginning
      list.insertJob(job1); // oldest, should be at end

      List<Job> jobs = list.getJobs();

      Job fetchJob1 = jobs.get(2);
      Job fetchJob2 = jobs.get(1);
      Job fetchJob3 = jobs.get(0);

      Assert.assertEquals(id1, fetchJob1.id);
      Assert.assertEquals(id2, fetchJob2.id);
      Assert.assertEquals(id3, fetchJob3.id);
   }

   // setInitialJobs -------------------------------------------

   /**
    * Test adding a batch of jobs. These should come back sorted by the
    * "recorded" field, with the most recently recorded at the beginning of the list
    * (position 0).
    */
   public void testSetInitialJobs()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(),
            new FakeLauncherJobManager());

      ArrayList<Job> jobs = new ArrayList<>();

      Job job1 = getJob1();
      String id1 = job1.id;
      Job job2 = getJob2();
      String id2 = job2.id;
      Job job3 = getJob3();
      String id3 = job3.id;

      jobs.add(job2); // middle-aged item, should stay in middle
      jobs.add(job1); // oldest item, should be at the end
      jobs.add(job3); // newest item, should be at beginning of list

      list.setInitialJobs(jobs);

      Assert.assertEquals(3, list.jobCount());

      List<Job> sortedJobs = list.getJobs();

      Job fetchJob1 = sortedJobs.get(2);
      Job fetchJob2 = sortedJobs.get(1);
      Job fetchJob3 = sortedJobs.get(0);

      Assert.assertEquals(id1, fetchJob1.id);
      Assert.assertEquals(id2, fetchJob2.id);
      Assert.assertEquals(id3, fetchJob3.id);
   }
   /**
    * Test adding a batch of jobs. These should come back sorted by the
    * "state" field, in this order:
    * 
    * JobConstants.STATE_IDLE
    * JobConstants.STATE_RUNNING
    * JobConstants.STATE_SUCCEEDED
    * JobConstants.STATE_FAILED
    * JobConstants.STATE_CANCELLED
    * 
    * Within each state, jobs should still be sorted by "recorded" field,
    * with the most recently recorded at the beginning of the list.
    * 
    * Then resort by "recorded" and check the order again.
    */
   public void testSetInitialJobsSortedByState()
   {
      FakeSortOrderPref sortOrder = new FakeSortOrderPref();
      sortOrder.setSortOrder(UIPrefsAccessor.JOBS_SORT_STATE);
   
      LauncherJobsList list = new LauncherJobsList(sortOrder,
            new FakeLauncherJobManager());
   
      ArrayList<Job> jobs = new ArrayList<>();
   
      Job job1 = getJob1();
      String id1 = job1.id;
      Job job2 = getJob2();
      String id2 = job2.id;
      Job job3 = getJob3();
      String id3 = job3.id;
      Job job4 = getJob4();
      String id4 = job4.id;
      Job job5 = getJob5();
      String id5 = job5.id;
   
      jobs.add(job2); // (running) middle-aged item, should stay in middle of running jobs
      jobs.add(job1); // (running) oldest item, should be at the end of running jobs
      jobs.add(job3); // (running) newest item, should be at beginning of list of running jobs
      jobs.add(job5); // (succeeded) should appear at end of list
      jobs.add(job4); // (idle) should appear at beginning of list
   
      list.setInitialJobs(jobs);
   
      Assert.assertEquals(5, list.jobCount());
   
      List<Job> sortedJobs = list.getJobs();
   
      Job fetchJob1 = sortedJobs.get(3);
      Job fetchJob2 = sortedJobs.get(2);
      Job fetchJob3 = sortedJobs.get(1);
      Job fetchJob4 = sortedJobs.get(0);
      Job fetchJob5 = sortedJobs.get(4);
   
      Assert.assertEquals(id1, fetchJob1.id);
      Assert.assertEquals(id2, fetchJob2.id);
      Assert.assertEquals(id3, fetchJob3.id);
      Assert.assertEquals(id4, fetchJob4.id);
      Assert.assertEquals(id5, fetchJob5.id);
      
      // resort by "recorded"
      sortOrder.setSortOrder(UIPrefsAccessor.JOBS_SORT_RECORDED);
      list.resort();
      sortedJobs = list.getJobs();
      
      fetchJob1 = sortedJobs.get(4);
      fetchJob2 = sortedJobs.get(3);
      fetchJob3 = sortedJobs.get(2);
      fetchJob4 = sortedJobs.get(1);
      fetchJob5 = sortedJobs.get(0);
   
      Assert.assertEquals(id1, fetchJob1.id);
      Assert.assertEquals(id2, fetchJob2.id);
      Assert.assertEquals(id3, fetchJob3.id);
      Assert.assertEquals(id4, fetchJob4.id);
      Assert.assertEquals(id5, fetchJob5.id);
   }

   // clear ----------------------------------------------------

   public void testClearJobs()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(),
            new FakeLauncherJobManager());

      ArrayList<Job> jobs = new ArrayList<>();

      jobs.add(getJob1());
      jobs.add(getJob2());
      jobs.add(getJob3());

      list.setInitialJobs(jobs);

      Assert.assertEquals(3, list.jobCount());

      list.clear();

      Assert.assertEquals(0, list.jobCount());
      List<Job> fetchedJobs = list.getJobs();
      Assert.assertEquals(0, fetchedJobs.size());
   }

   // remove ----------------------------------------------------

   public void testRemoveJob()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(),
            new FakeLauncherJobManager());

      ArrayList<Job> jobs = new ArrayList<>();

      Job job1 = getJob1();
      Job job2 = getJob2();
      String id2 = job2.id;
      Job job3 = getJob3();

      jobs.add(job2); // middle-aged item, should stay in middle
      jobs.add(job1); // oldest item, should be at the end
      jobs.add(job3); // newest item, should be at beginning of list

      list.setInitialJobs(jobs);

      Assert.assertEquals(3, list.jobCount());

      Job fetchJob2 = list.getJob(id2);
      Assert.assertNotNull(fetchJob2);

      Assert.assertTrue(list.removeJob(job2));
      Job fetchJob2Again = list.getJob(id2);
      Assert.assertNull(fetchJob2Again);
      Assert.assertEquals(2, list.jobCount());
   }

   // update ----------------------------------------------------

   public void testUpdateJob()
   {
      LauncherJobsList list = new LauncherJobsList(
            new FakeSortOrderPref(),
            new FakeLauncherJobManager());

      ArrayList<Job> jobs = new ArrayList<>();

      Job job1 = getJob1();
      Job job2 = getJob2();
      String id2 = job2.id;
      Job job3 = getJob3();

      jobs.add(job2);
      jobs.add(job1);
      jobs.add(job3);

      list.setInitialJobs(jobs);

      Job job2Modified = getJob2();
      job2Modified.name = "New and Improved";

      list.updateJob(job2Modified);

      Job fetchedJob = list.getJob(id2);
      Assert.assertEquals(job2Modified.name, fetchedJob.name);

      // updateJob does computations in JobItem, based on state changes,
      // but that's better covered via JobItem tests
   }

}

